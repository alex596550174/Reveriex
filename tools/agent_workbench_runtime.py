"""已开启会话的只读状态采集。 / Read-only status metadata for already-open sessions."""
import datetime
import json
import os
import re
import sqlite3
import time
from contextlib import closing
from pathlib import Path
from urllib.parse import unquote

import agent_workbench as wb
from agent_workbench_logs import SessionFiles, deepseek_session, grok_session


def read_db(path):
    return sqlite3.connect(path.resolve().as_uri() + "?mode=ro", uri=True, timeout=.15)


def project_name(path):
    return re.split(r"[\\/]", unquote(str(path)).rstrip("/\\"))[-1]


def timestamp(value):
    moment = datetime.datetime.fromisoformat(value.replace("Z", "+00:00"))
    return moment.timestamp()


def codex_activity(entry):
    p = entry.get("payload") or {}
    kind = p.get("type")
    if entry.get("type") == "event_msg":
        return {"task_started": "thinking", "task_complete": "done",
                "turn_aborted": "idle"}.get(kind)
    if entry.get("type") == "response_item":
        if kind in ("custom_tool_call", "function_call"):
            return wb.tool_state({"tool_name": p.get("name")})
        if kind == "message" and p.get("role") == "assistant" and p.get("phase") == "final_answer":
            return "done"
    return None


class RuntimeStatus:
    """事件时间来自客户端；轮询不会给旧工作续期。 / Polling never refreshes old event timestamps."""

    def __init__(self, home=None, codex_home=None):
        self.home = Path(home or Path.home())
        self.codex_home = Path(codex_home or os.environ.get("CODEX_HOME") or self.home / ".codex")
        self.offsets = {}
        self.seen = {}
        self.enabled = set()
        self.began = time.time()
        self.grok_files = SessionFiles()
        self.deepseek_files = SessionFiles()

    def grok(self):
        root = Path(os.environ.get("GROK_HOME") or self.home/".grok")/"sessions"
        return self.grok_files.events(root, "events.jsonl", grok_session)

    def deepseek(self):
        root = Path(os.environ.get("DSH_HOME") or self.home/".dsh")/"sessions"
        return self.deepseek_files.events(root, "session.v4.jsonl.zstd", deepseek_session)

    def update(self, enabled):
        # 重新勾选时重读当前证据。 / Re-read current evidence when a source is re-enabled.
        if "codex" in enabled - self.enabled:
            self.offsets.clear()
        for client in enabled - self.enabled:
            self.seen = {key: val for key, val in self.seen.items() if key[0] != client}
        self.enabled = set(enabled)
        for client, scan in (("codex", self.codex), ("antigravity", self.antigravity),
                             ("grok", self.grok), ("deepseek", self.deepseek)):
            if client not in enabled:
                continue
            try:
                events = scan()
                for session, project, state, at in events:
                    key = client, session
                    previous = self.seen.get(key)
                    now = time.time()
                    recent_result = client in ("grok", "deepseek") and state in ("idle", "done", "error")
                    if previous == (state, at) or at < now - (86400 if recent_result else 900) or at > now + 5:
                        continue
                    if key not in self.seen and (state == "stale" or not recent_result and state in ("idle", "done") and at < self.began):
                        continue
                    # 摘要撤回运行标记时修改时间可能倒退。 / A cleared run flag can arrive with an older summary timestamp.
                    effective = now if state == "stale" and previous and previous[0] != state and at <= previous[1] else at
                    wb.record(client, session, project, state, observed_at=effective)
                    self.seen[key] = state, at
            except (sqlite3.Error, OSError, ValueError):
                # 版本差异或独占写时跳过本轮；原生 hooks 可独立工作。 / Native hooks remain independent of busy or changed metadata.
                continue

    def codex(self):
        candidates = [p for p in self.codex_home.glob("state_*.sqlite")
                      if re.fullmatch(r"state_\d+", p.stem)]
        if not candidates:
            return
        db = max(candidates, key=lambda p: int(p.stem.split("_")[1]))
        with closing(read_db(db)) as conn:
            rows = conn.execute("SELECT id,cwd,rollout_path FROM threads WHERE archived=0 AND "
                                "(thread_source='user' OR thread_source IS NULL) ORDER BY updated_at DESC LIMIT 32").fetchall()
        root = (self.codex_home / "sessions").resolve()
        active_paths = set()
        for session, cwd, filename in rows:
            try:
                path = Path(filename).resolve()
                if not path.is_relative_to(root):
                    continue
                info = path.stat()
                active_paths.add(path)
                end = self.offsets.get(path, -1)
                if end == info.st_size:
                    continue
                limit = 512 * 1024
                first = max(0, info.st_size - limit)
                resume = 0 <= end <= info.st_size and end >= first
                with path.open("rb") as stream:
                    stream.seek(end if resume else first)
                    if not resume and first:
                        stream.readline(limit)
                    chunk = stream.read(limit)
                    used = chunk.rfind(b"\n") + 1
                    self.offsets[path] = stream.tell() - len(chunk) + used
                for line in reversed(chunk[:used].splitlines()):
                    try:
                        entry = json.loads(line)
                        state = codex_activity(entry)
                        if state:
                            yield session, project_name(cwd), state, timestamp(entry["timestamp"])
                            break
                    except (KeyError, ValueError, TypeError):
                        continue
            except OSError:
                continue
        self.offsets = {p: v for p, v in self.offsets.items() if p in active_paths}

    def antigravity(self):
        recent = {}
        for folder in ("antigravity", "antigravity-cli"):
            root = self.home / ".gemini" / folder
            path = root / "conversation_summaries.db"
            if not path.is_file():
                continue
            try:
                with closing(read_db(path)) as conn:
                    rows = conn.execute("SELECT conversation_id,workspace_uris,status,not_fully_idle,killed,last_modified_time "
                                        "FROM conversation_summaries WHERE parent_conversation_id IS NULL OR "
                                        "parent_conversation_id='' ORDER BY last_modified_time DESC LIMIT 24").fetchall()
                for session, uris, status, busy, killed, modified in rows:
                    if not session or not modified:
                        continue
                    at = timestamp(modified)
                    if killed or status == "CASCADE_RUN_STATUS_IDLE" and not busy:
                        state = "idle"
                    elif status == "CASCADE_RUN_STATUS_RUNNING" or busy:
                        state = "working"
                    else:
                        state = "stale"
                    paths = json.loads(uris or "[]")
                    project = project_name(paths[0]) if paths else "Antigravity"
                    if session not in recent or at > recent[session][2]:
                        recent[session] = project, state, at
            except (sqlite3.Error, OSError, ValueError, TypeError):
                continue
        for session, row in recent.items():
            yield session, *row
