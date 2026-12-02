"""仅读本地会话事件，不保存对话内容。 / Read local lifecycle events without retaining conversation content."""
import datetime
import io
import json
import time
from pathlib import Path

import agent_workbench as wb

TAIL = 512 * 1024
MAGIC = b"\x28\xb5\x2f\xfd"
WINDOW = 8 * 1024 * 1024


def event_time(value):
    if isinstance(value, (int, float)):
        return value / 1000
    return datetime.datetime.fromisoformat(value.replace("Z", "+00:00")).timestamp()


def grok_event(row):
    kind = row.get("type")
    if kind == "turn_started":
        return "thinking"
    if kind == "permission_requested":
        return "waiting"
    if kind == "permission_resolved":
        return "working"
    if kind == "tool_started":
        return wb.tool_state({"tool_name": row.get("tool_name")})
    if kind == "tool_completed":
        return "working" if row.get("outcome") == "success" else "error"
    if kind == "turn_ended":
        outcome = row.get("outcome")
        if outcome in ("cancelled", "interrupted", "canceled"):
            return "idle"
        return "done" if outcome in ("completed", "success") else "error"


def deepseek_event(row):
    kind = row.get("type")
    data = row.get("data") or {}
    if kind in ("turn/start", "step/start"):
        return "thinking"
    if kind == "approval/asked":
        return "waiting"
    if kind == "approval/decided":
        return "working"
    if kind == "tool/call":
        return wb.tool_state({"tool_name": data.get("name")})
    if kind == "tool/result":
        return "error" if data.get("error") or (data.get("message") or {}).get("isError") else "working"
    if kind == "turn/end":
        reason = data.get("reason") or {}
        code = reason.get("kind") if isinstance(reason, dict) else reason
        if code in ("aborted", "cancelled", "canceled", "interrupted"):
            return "idle"
        if code in ("error", "failed"):
            return "error"
        return "done" if code == "completed" else "stale"


def latest(lines, mapper, stamp):
    for line in reversed(lines):
        try:
            row = json.loads(line)
            state = mapper(row)
            if state:
                return state, event_time(row[stamp])
        except (AttributeError, KeyError, TypeError, ValueError, OverflowError):
            continue
    return None


def grok_session(path):
    with path.open("rb") as stream:
        offset = max(0, stream.seek(0, 2) - TAIL)
        stream.seek(offset)
        if offset:
            stream.readline(TAIL)
        tail = stream.read(TAIL)
    end = tail.rfind(b"\n")
    result = latest(tail[:end].splitlines(), grok_event, "ts") if end >= 0 else None
    if not result:
        return None
    from urllib.parse import unquote
    project = unquote(path.parent.parent.name)
    return path.parent.name, project, *result


def read_frame(zstd, data, limit):
    with zstd.ZstdDecompressor(max_window_size=WINDOW).stream_reader(io.BytesIO(data)) as reader:
        return reader.read(limit+1)


def deepseek_session(path):
    import zstandard as zstd
    try:
        return deepseek_frames(path, zstd)
    except zstd.ZstdError:
        return None


def deepseek_frames(path, zstd):
    with path.open("rb") as stream:
        # 文件头中的会话 ID 与 cwd 独立于显示名称。 / The header carries the canonical ID and workspace.
        with zstd.ZstdDecompressor(max_window_size=WINDOW).stream_reader(stream, closefd=False) as reader:
            with io.BufferedReader(reader) as lines:
                header = json.loads(lines.readline(64*1024))
        if not isinstance(header, dict) or header.get("type") != "session" or not isinstance(header.get("id"), str):
            return None
        offset = max(0, stream.seek(0, 2) - TAIL)
        stream.seek(offset)
        tail = stream.read(TAIL)
    # 追加的 zstd 帧可独立解压；只读尾部并限制解压字节数。 / Appended zstd frames decode independently within a bounded tail and output budget.
    end = len(tail)
    budget = 4*1024*1024
    while end and budget > 0:
        start = tail.rfind(MAGIC, 0, end)
        if start < 0:
            break
        try:
            cap = min(1024*1024, budget)
            raw = read_frame(zstd, tail[start:end], cap)
            budget -= len(raw)
            newline = raw.rfind(b"\n")
            if newline >= 0:
                result = latest(raw[:newline].splitlines(), deepseek_event, "time")
                if result:
                    return header["id"], str(header.get("cwd") or "DeepSeek"), *result
        except zstd.ZstdError:
            pass
        end = start
    return None


class SessionFiles:
    def __init__(self):
        self.paths = []
        self.cache = {}
        self.scan_at = 0

    def events(self, root, filename, reader):
        now = time.time()
        if time.monotonic() >= self.scan_at:
            self.scan_at = time.monotonic()+12
            choices = []
            for path in root.glob("*/*/"+filename):
                try:
                    info = path.stat()
                    choices.append((max(info.st_mtime, path.parent.stat().st_mtime), path))
                except OSError:
                    continue
            self.paths = [p for _,p in sorted(choices, reverse=True)[:32]]
            self.cache = {p:v for p,v in self.cache.items() if p in self.paths}
        last_terminal = None
        for path in self.paths:
            try:
                info = path.stat()
                signature = info.st_size, info.st_mtime_ns
                saved, event = self.cache.get(path, (None, None))
                if signature != saved:
                    event = reader(path)
                    self.cache[path] = signature, event
                if not event:
                    continue
                sid, cwd, state, at = event
                if at < now-86400 or at > now+5:
                    continue
                project = cwd.replace("\\", "/").rstrip("/").split("/")[-1]
                item = sid, project, state, at
                if state in ("done", "error", "idle"):
                    if not last_terminal or at > last_terminal[-1]:
                        last_terminal = item
                elif at >= now-900:
                    yield item
            except (OSError, ImportError, ValueError, TypeError, EOFError):
                continue
        if last_terminal:
            yield last_terminal
