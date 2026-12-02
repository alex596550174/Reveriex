"""AI看板的会话与生命周期回归。 / Session and lifecycle regression tests for the AI dashboard."""
import importlib.util
import json
import pathlib
import tempfile
import unittest
from unittest.mock import Mock, patch

PATH = pathlib.Path(__file__).resolve().parents[2] / "tools" / "agent_workbench.py"
spec = importlib.util.spec_from_file_location("agent_workbench", PATH)
wb = importlib.util.module_from_spec(spec)
spec.loader.exec_module(wb)


class WorkbenchTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        root = patch.object(wb, "ROOT", pathlib.Path(temp.name))
        root.start()
        self.addCleanup(root.stop)

    def test_client_payloads(self):
        wb.observe("codex", {"session_id": "x", "cwd": "/books/Reader", "tool_name": "apply_patch"}, "PreToolUse")
        wb.observe("antigravity", {"conversationId": "y", "toolCall": {"name": "run_command",
                   "args": {"CommandLine": "ctest --test-dir build"}}, "cwd": "/ui/Desk"}, "PreToolUse")
        wb.observe("grok", {"sessionId": "z", "toolName": "read_file", "cwd": r"C:\dev\Project"}, "PreToolUse")
        wb.observe("deepseek", {"session_id": "session", "cwd": "/harness/AI看板"}, "UserPromptSubmit")
        line = wb.snapshot().decode()
        self.assertIn("|2|Reader", line)
        self.assertIn("|3|Desk", line)
        self.assertIn("|8|Project", line)
        self.assertIn("|1|AI看板", line)
        self.assertNotIn("ctest", line)
        wb.observe("antigravity", {"conversationId": "y", "fullyIdle": False, "cwd": "/ui/Desk"}, "Stop")
        self.assertIn("|7|Desk", wb.snapshot().decode())

    def test_capacity_expiry_and_cleanup(self):
        with patch.object(wb.time, "time", return_value=1000):
            for i in range(6):
                wb.record("codex", str(i), "a"*29 + "AI看板|\n", "waiting" if i == 0 else "working")
            line = wb.snapshot().splitlines()[-1]
            self.assertTrue(line.startswith(b"PNW2 1/6\t"))
            self.assertEqual(line.count(b"\t"), 6)
            self.assertIn(b"|4|", line)
            self.assertLess(len(line), 384)
            self.assertNotIn("|\n", line.decode())
        with patch.object(wb.time, "time", return_value=2000):
            self.assertEqual(wb.snapshot().count(b"|9|"), 1)
        with patch.object(wb.time, "time", return_value=100000):
            self.assertEqual(wb.snapshot(), b"PNW1\n")

    def test_serial_legacy_preview_and_unbounded_host_pages(self):
        rows = [(i % 4, f"{i:08x}", 7, "项"*12, 1000) for i in range(73)]
        payload = wb.snapshot(rows)
        pages = payload.splitlines()[2:]
        self.assertEqual(len(pages), 13)
        self.assertTrue(pages[-1].startswith(b"PNW2 13/73\t"))
        self.assertTrue(all(len(page)+2 <= 384 for page in pages))
        port = Mock()
        port.write.side_effect = len
        wb.write_snapshot(port, payload)
        sent = port.write.call_args.args[0].splitlines()
        self.assertEqual(sent[0], b"PNW2 legacy")
        self.assertTrue(sent[1].startswith(b"PNW1\t"))
        self.assertEqual(sent[1].count(b"\t"), 4)
        self.assertEqual(sent[2:], pages)
        wb.write_snapshot(port, wb.snapshot(rows[:4]))
        self.assertEqual(port.write.call_args.args[0], wb.snapshot(rows[:4]))

    def test_completed_turn_expires_and_new_work_reappears(self):
        with patch.object(wb.time, "time", return_value=1000):
            for i in range(6):
                wb.record("codex", str(i), "active", "working")
            wb.record("deepseek", "finished", "finished", "done")
        with patch.object(wb.time, "time", return_value=1299):
            for i in range(6):
                wb.record("codex", str(i), "active", "working")
            self.assertEqual(len(wb.visible_sessions()), 7)
            wb.record("deepseek", "finished", "finished", "ended")
        with patch.object(wb.time, "time", return_value=1300):
            self.assertEqual(len(wb.visible_sessions()), 6)
            self.assertNotIn(b"|finished", wb.snapshot())
            wb.record("deepseek", "finished", "finished", "done", observed_at=1000)
            self.assertNotIn(b"|finished", wb.snapshot())
            wb.record("deepseek", "finished", "finished", "thinking")
            self.assertIn(b"|1|finished", wb.snapshot())
            self.assertEqual(len(wb.visible_sessions()), 7)

    def test_one_recent_timeout_per_provider_after_all_live_work(self):
        with patch.object(wb.time, "time", return_value=2000):
            wb.record("codex", "idle", "old idle", "idle", observed_at=1500)
            wb.record("codex", "old", "silent worker", "working", observed_at=1700)
            wb.record("codex", "done", "expired done", "done", observed_at=1700)
            wb.record("grok", "old", "old error", "error", observed_at=1600)
            wb.record("grok", "last", "latest idle", "idle", observed_at=1650)
            wb.record("deepseek", "old", "silent error", "error", observed_at=1655)
            wb.record("deepseek", "old", "silent error", "ended")
            wb.record("codex", "run1", "active one", "editing", observed_at=1701)
            wb.record("codex", "run2", "active two", "testing", observed_at=1999)
            wb.record("antigravity", "attention", "attention", "waiting", observed_at=1950)
            wb.record("antigravity", "finish", "recent done", "done", observed_at=1990)
            rows = wb.visible_sessions()
            self.assertEqual(rows[0][3], "attention")
            self.assertEqual({r[3] for r in rows[1:3]}, {"active one", "active two"})
            self.assertEqual(rows[3][3], "recent done")
            self.assertEqual({(r[3], r[2]) for r in rows[4:]},
                             {("silent worker", 9), ("latest idle", 0), ("silent error", 6)})
            self.assertNotIn(b"silent", wb.snapshot(rows).splitlines()[1])
            self.assertEqual(wb.visible_sessions(), rows)
            wb.record("codex", "idle", "old idle", "reading", observed_at=2000)
            self.assertIn(("old idle", 8), [(r[3], r[2]) for r in wb.visible_sessions()[:4]])
            wb.set_enabled("grok", False)
            self.assertFalse(any(r[0] == 2 for r in wb.visible_sessions()))

    def test_stop_and_end(self):
        payload = {"session_id": "x", "cwd": "/a/Book"}
        wb.observe("codex", payload, "PermissionRequest")
        self.assertIn(b"|4|Book", wb.snapshot())
        wb.observe("codex", payload, "Stop")
        wb.observe("codex", payload, "SessionEnd")
        self.assertIn(b"|5|Book", wb.snapshot())
        wb.record("codex", "x", "Book", "close")
        self.assertEqual(wb.snapshot(), b"PNW1\n")
        for client in wb.CLIENTS:
            self.assertIn("PreToolUse", json.dumps(wb.hook_config(client)))
