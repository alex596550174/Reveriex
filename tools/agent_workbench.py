"""PicoNano AI看板的 USB 桥接器与只读事件钩子。 / USB bridge and observational hooks for the PicoNano AI dashboard."""
import argparse
import contextlib
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import shlex
import sqlite3
import subprocess
import sys
import tempfile
import time

CLIENTS = ("codex", "antigravity", "grok", "deepseek")
PAGE_SIZE = 6
SESSION_FRESH_SECONDS = 5 * 60
STATES = ("idle", "thinking", "editing", "testing", "waiting", "done", "error", "working", "reading", "stale")
ROOT = Path(os.environ.get("PICONANO_WORKBENCH_DIR", Path.home() / ".piconano" / "workbench"))
HOOKS = {
    "codex": ("UserPromptSubmit", "PreToolUse", "PermissionRequest", "PostToolUse", "Stop", "Interrupt", "SessionEnd"),
    "antigravity": ("PreInvocation", "PreToolUse", "PostToolUse", "Stop"),
    "grok": ("UserPromptSubmit", "PreToolUse", "PostToolUse", "PostToolUseFailure", "Notification", "Stop", "StopFailure", "SessionEnd"),
    "deepseek": ("UserPromptSubmit", "PreToolUse", "PostToolUse", "Stop"),
}


@contextlib.contextmanager
def database():
    ROOT.mkdir(mode=0o700, parents=True, exist_ok=True)
    with contextlib.closing(sqlite3.connect(ROOT / "sessions.sqlite3", timeout=2)) as db, db:
        db.execute("CREATE TABLE IF NOT EXISTS sessions "
                   "(id TEXT PRIMARY KEY, client INTEGER, project TEXT, state INTEGER, updated REAL)")
        db.execute("CREATE TABLE IF NOT EXISTS monitoring (client INTEGER PRIMARY KEY, enabled INTEGER NOT NULL)")
        yield db


def enabled_clients():
    with database() as db:
        disabled = {row[0] for row in db.execute("SELECT client FROM monitoring WHERE enabled=0")}
    return {client for index, client in enumerate(CLIENTS) if index not in disabled}


def set_enabled(client, enabled):
    index = CLIENTS.index(client)
    with database() as db:
        db.execute("INSERT OR REPLACE INTO monitoring VALUES(?,?)", (index, int(enabled)))
        if not enabled:
            db.execute("DELETE FROM sessions WHERE client=?", (index,))


def record(client, session, project, state, *, observed_at=None):
    sid = hashlib.sha256((client + "\0" + session).encode()).hexdigest()[:8]
    project = "".join(c for c in project if c.isprintable() and c != "|").strip()
    project = project.encode()[:36].decode(errors="ignore") or client
    with database() as db:
        index = CLIENTS.index(client)
        db.execute("BEGIN IMMEDIATE")
        if db.execute("SELECT 1 FROM monitoring WHERE client=? AND enabled=0", (index,)).fetchone():
            return
        if state == "ended":
            # 客户端关闭已经结束的会话时保留原结束时间。/ A session-close callback must not renew a completed turn's display time.
            db.execute("UPDATE sessions SET state=CASE WHEN state=6 THEN 6 ELSE 5 END, "
                       "updated=CASE WHEN state IN (5,6) THEN updated ELSE ? END WHERE id=?", (time.time(), sid))
        elif state == "close":
            db.execute("DELETE FROM sessions WHERE id=?", (sid,))
        else:
            updated = time.time() if observed_at is None else observed_at
            if observed_at is not None and state in ("idle", "stale"):
                terminal = db.execute("SELECT 1 FROM sessions WHERE id=? AND state IN (5,6)", (sid,)).fetchone()
                if terminal:
                    return
            db.execute("INSERT INTO sessions VALUES(?,?,?,?,?) ON CONFLICT(id) DO UPDATE SET "
                       "client=excluded.client,project=excluded.project,state=excluded.state,updated=excluded.updated "
                       "WHERE sessions.updated<=excluded.updated",
                       (sid, index, project, STATES.index(state), updated))


def visible_sessions():
    now = time.time()
    with database() as db:
        db.execute("DELETE FROM sessions WHERE updated < ?", (now - 86400,))
        # 先排除过期的完成记录，再按来源保留最近一条超时记录。/ Exclude expired completions before choosing one timed-out session per provider.
        return db.execute("""
            WITH eligible AS (
                SELECT *, (updated<=:cutoff OR state=9) AS timed_out FROM sessions
                WHERE client NOT IN (SELECT client FROM monitoring WHERE enabled=0)
                  AND (state!=5 OR updated>:cutoff)
            ), by_age AS (
                SELECT *, ROW_NUMBER() OVER (PARTITION BY client,timed_out ORDER BY updated DESC,id) AS age_rank
                FROM eligible
            ), priorities AS (
                SELECT client,id,project,updated,
                       CASE WHEN timed_out AND state NOT IN (0,6) THEN 9 ELSE state END AS stage,
                       CASE WHEN timed_out THEN 4 WHEN state=4 THEN 0
                            WHEN state IN (1,2,3,7,8) THEN 1 WHEN state=6 THEN 2 ELSE 3 END AS priority
                FROM by_age WHERE NOT timed_out OR age_rank=1
            ), ranked AS (
                SELECT *, ROW_NUMBER() OVER (PARTITION BY client ORDER BY priority, id) AS position
                FROM priorities
            )
            SELECT client,id,stage,project,updated FROM ranked
            ORDER BY priority,position,client,id
            """, {"cutoff": now - SESSION_FRESH_SECONDS}).fetchall()


def snapshot(rows=None):
    rows = visible_sessions() if rows is None else rows
    def encode(header, items):
        return header + "".join(f"\t{c}|{s}|{v}|{p}" for c, s, v, p, _ in items) + "\n"
    if len(rows) <= 4:
        return encode("PNW1", rows).encode()
    # 旧固件与多页设备使用同一优先顺序。/ The legacy preview follows the same display order as the paged roster.
    lines = ["PNW2 legacy\n", encode("PNW1", rows[:4])]
    for offset in range(0, len(rows), PAGE_SIZE):
        header = f"PNW2 {offset // PAGE_SIZE + 1}/{len(rows)}"
        lines.append(encode(header, rows[offset:offset + PAGE_SIZE]))
    return "".join(lines).encode()


def tool_state(payload):
    call = payload.get("toolCall") or {}
    name = str(payload.get("tool_name") or payload.get("toolName") or call.get("name") or "").lower()
    if any(k in name for k in ("write", "edit", "patch", "replace")):
        return "editing"
    if any(k in name for k in ("read", "view", "search", "list", "grep")):
        return "reading"
    args = payload.get("tool_input") or payload.get("toolInput") or call.get("args") or {}
    if isinstance(args, dict):
        cmd = str(args.get("command") or args.get("cmd") or args.get("CommandLine") or "")
        if re.match(r"^\s*(?:pytest\b|ctest\b|python(?:3)?\s+-m\s+(?:pytest|unittest)\b|"
                    r"npm\s+(?:run\s+)?test\b|cargo\s+test\b|go\s+test\b)", cmd):
            return "testing"
    return "working"


def observe(client, payload, event):
    event = (event or payload.get("hook_event_name") or payload.get("hookEventName") or
             os.environ.get("GROK_HOOK_EVENT", "")).replace("_", "").lower()
    session = payload.get("session_id") or payload.get("sessionId") or payload.get("conversationId") or os.environ.get("GROK_SESSION_ID")
    if not isinstance(session, str) or not session:
        return
    if event in ("userpromptsubmit", "preinvocation"):
        state = "thinking"
    elif event == "pretooluse":
        state = tool_state(payload)
    elif event == "permissionrequest" or (event == "notification" and (payload.get("notification_type") or payload.get("notificationType")) == "permission_prompt"):
        state = "waiting"
    elif event == "posttooluse":
        state = "working"
    elif event in ("posttoolusefailure", "stopfailure"):
        state = "error"
    elif event == "stop":
        if payload.get("fullyIdle") is False:
            state = "working"
        elif payload.get("terminationReason") == "ERROR":
            state = "error"
        else:
            state = "done"
    elif event in ("interrupt", "stopcancelled"):
        state = "idle"
    elif event == "sessionend":
        state = "ended"
    else:
        return
    cwd = str(payload.get("cwd") or os.getcwd()).rstrip("/\\")
    record(client, session, re.split(r"[/\\]", cwd)[-1], state)


def hook_config(client):
    quote = subprocess.list2cmdline if os.name == "nt" else shlex.join
    interpreter = getattr(sys, "_base_executable", sys.executable) if os.name == "nt" else sys.executable
    rules = {}
    for event in HOOKS[client]:
        command = quote([Path(interpreter).as_posix(), Path(__file__).resolve().as_posix(), "hook", client, "--event", event])
        handler = {"type": "command", "command": command}
        grouped = {"hooks": [handler]}
        if event in ("PreToolUse", "PostToolUse", "PostToolUseFailure"):
            grouped["matcher"] = ".*"
        rules[event] = [handler if client == "antigravity" and event not in ("PreToolUse", "PostToolUse") else grouped]
    if client == "antigravity":
        return {"piconano-workbench": rules}
    return {"hooks": rules}


def write_file(path, payload):
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as f:
        temporary = Path(f.name)
    try:
        temporary.write_bytes(payload)
        temporary.replace(path)
    finally:
        temporary.unlink(missing_ok=True)


def install_hooks(client, path):
    """只追加本应用的事件，保留其他规则。 / Append this application's events, preserving other rules."""
    original = path.read_bytes() if path.exists() else None
    data = json.loads(original.decode("utf-8-sig")) if original is not None else {}
    generated = hook_config(client)
    group = next(iter(generated))
    target = data.setdefault(group, {})
    for event, rules in generated[group].items():
        entries = target.setdefault(event, [])
        for rule in rules:
            if rule not in entries:
                entries.append(rule)
    if original is not None and data == json.loads(original.decode("utf-8-sig")):
        return None
    path.parent.mkdir(parents=True, exist_ok=True)
    backup = None
    if original is not None:
        backup = path.with_name(path.name + f".piconano-{time.time_ns()}.bak")
        shutil.copy2(path, backup)
    if (path.read_bytes() if path.exists() else None) != original:
        raise RuntimeError(f"Configuration changed during merge: {path}")
    write_file(path, (json.dumps(data, ensure_ascii=False, indent=2) + "\n").encode())
    return backup


def open_port(name):
    import serial
    port = serial.Serial(port=None, baudrate=115200, timeout=0, write_timeout=1)
    port.dtr = port.rts = False
    port.port = name
    port.open()
    return port


def write_snapshot(port, payload):
    port.reset_input_buffer()
    if port.write(payload) != len(payload):
        raise OSError("Incomplete AI dashboard snapshot")


def bridge(args):
    port = None
    if args.port:
        import serial
    try:
        while True:
            payload = snapshot()
            if args.port:
                try:
                    if port is None:
                        port = open_port(args.port)
                        print(f"USB {args.port}", file=sys.stderr, flush=True)
                    write_snapshot(port, payload)
                except (OSError, serial.SerialException) as exc:
                    if port is not None:
                        port.close()
                    port = None
                    print(f"{args.port}: {exc}", file=sys.stderr, flush=True)
            else:
                write_file(args.snapshot_file, payload)
            time.sleep(2)
    finally:
        if port is not None:
            port.close()


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    commands = cli.add_subparsers(dest="mode", required=True)
    send = commands.add_parser("bridge", help="Send snapshots over USB or to the SDL file port")
    target = send.add_mutually_exclusive_group(required=True)
    target.add_argument("--port")
    target.add_argument("--snapshot-file", type=Path)
    for name in ("hook", "config", "report"):
        cmd = commands.add_parser(name)
        cmd.add_argument("client", choices=CLIENTS)
        if name == "hook":
            cmd.add_argument("--event")
        if name == "report":
            cmd.add_argument("session")
            cmd.add_argument("state", choices=STATES[:-1] + ("close",))
            cmd.add_argument("--project", default=Path.cwd().name)
    args = cli.parse_args()
    if args.mode == "report":
        record(args.client, args.session, args.project, args.state)
    elif args.mode == "hook":
        # 钩子只观察；状态桥故障不阻断客户端。 / Observe only; reporting failures leave clients running.
        try:
            if args.client not in enabled_clients():
                return
            raw = sys.stdin.buffer.read(1024 * 1024 + 1)
            if len(raw) <= 1024 * 1024:
                payload = json.loads(raw)
                if isinstance(payload, dict):
                    observe(args.client, payload, args.event)
        except (sqlite3.Error, OSError, ValueError, TypeError, AttributeError):
            pass
    elif args.mode == "config":
        print(json.dumps(hook_config(args.client), ensure_ascii=False, indent=2))
    else:
        bridge(args)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
    except ModuleNotFoundError as exc:
        if exc.name != "serial":
            raise
        sys.exit("USB bridge requires pyserial: python -m pip install pyserial")
