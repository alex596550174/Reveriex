"""桥接虚拟串口到真实 SDL 会话。 / Replay a bridge PTY snapshot through the SDL workbench."""
import importlib.util
import json
import os
import pathlib
import pty
import select
import subprocess
import sys
import tempfile
import time


def main():
    if importlib.util.find_spec("serial") is None:
        sys.exit(77)
    tool = pathlib.Path(__file__).resolve().parents[1] / "tools" / "agent_workbench.py"
    with tempfile.TemporaryDirectory() as td:
        root = pathlib.Path(td)
        books = root / "books"
        books.mkdir()
        env = dict(os.environ, SDL_VIDEODRIVER="dummy", PICONANO_WORKBENCH_DIR=td)
        hook = {"session_id": "test-only", "hook_event_name": "PermissionRequest", "cwd": "/demo/Reader"}
        subprocess.run([sys.executable, tool, "hook", "codex"], input=json.dumps(hook),
                       text=True, check=True, env=env)
        master, slave = pty.openpty()
        bridge = subprocess.Popen([sys.executable, tool, "bridge", "--port", os.ttyname(slave)],
                                  stdout=subprocess.DEVNULL, env=env)
        try:
            frame = bytearray()
            deadline = time.monotonic() + 8
            while b"\n" not in frame and time.monotonic() < deadline:
                if select.select([master], [], [], 0.5)[0]:
                    frame.extend(os.read(master, 256))
            assert frame.startswith(b"PNW1\t0|") and frame.endswith(b"|4|Reader\n"), frame
        finally:
            bridge.terminate()
            bridge.wait(timeout=5)
            os.close(master)
            os.close(slave)
        snapshot = root / "frame"
        snapshot.write_bytes(frame)
        env.update(PN_SIM_WORKBENCH_FILE=str(snapshot),
                   PN_SIM_LIBRARY_SCRIPT="library,tap:460:190,tap:556:888,wait:1000,tap:120:180,"
                                         "wait:4800,wait:4800,back,window-close")
        result = subprocess.run([sys.argv[1], "--library", books, "--state-dir", td], env=env,
                                capture_output=True, text=True, timeout=45)
        assert result.returncode == 0, result.stderr
        for expected in ("count=1 detail=0 demo=0 online=1", "count=1 detail=1 demo=0 online=1",
                         "count=1 detail=1 demo=0 online=0", "used=0 live=0"):
            assert expected in result.stdout, result.stdout
        print("hook -> bridge -> PTY -> SDL snapshot, focus, timeout, exit: passed")


if __name__ == "__main__":
    main()
