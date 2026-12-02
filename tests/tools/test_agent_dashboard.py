"""桌面看板的筛选、在途会话与设置合并回归。 / Desktop filters, active sessions and config merging."""
import datetime
import importlib.util
import json
import os
import sqlite3
import sys
import tempfile
import time
import unittest
from contextlib import closing
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2]/"tools"))
import agent_workbench as wb
from agent_workbench_runtime import RuntimeStatus


class DashboardTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        patched = patch.object(wb, "ROOT", self.root/"panel")
        patched.start()
        self.addCleanup(patched.stop)

    def test_grok_native_turn_and_partial_append(self):
        file = self.root/".grok/sessions/D%3A%5Cdev%5CBook/session1/events.jsonl"
        file.parent.mkdir(parents=True)
        scanner = RuntimeStatus(self.root, self.root/"codex")
        now = datetime.datetime.now(datetime.timezone.utc).isoformat()
        with patch.dict(os.environ, {"GROK_HOME":str(self.root/".grok")}):
            with file.open("w", encoding="utf8") as stream:
                stream.write(json.dumps({"type":"turn_started", "ts":now})+'\n{"incomplete"')
            scanner.update({"grok"})
            self.assertIn(b"|1|Book", wb.snapshot())
            file.write_text(json.dumps({"type":"turn_ended", "outcome":"completed", "ts":now})+"\n",encoding="utf8")
            scanner.update({"grok"})
            self.assertIn(b"|5|Book", wb.snapshot())

    @unittest.skipUnless(importlib.util.find_spec("zstandard"), "desktop dependency zstandard")
    def test_deepseek_concatenated_frames_and_older_completed_turn(self):
        import zstandard as zstd
        file = self.root/".dsh/sessions/encoded/session-x/session.v4.jsonl.zstd"
        file.parent.mkdir(parents=True)
        scanner = RuntimeStatus(self.root, self.root/"codex")
        def append(row):
            with file.open("ab") as stream:
                stream.write(zstd.ZstdCompressor().compress((json.dumps(row)+"\n").encode()))
        now = int(time.time()*1000)
        append({"type":"session","id":"session-x","cwd":"/work/Desk"})
        append({"type":"tool/call","time":now-3000,"data":{"name":"read_file"}})
        with patch.dict(os.environ, {"DSH_HOME":str(self.root/".dsh")}):
            scanner.update({"deepseek"})
            self.assertIn(b"|8|Desk", wb.snapshot())
            append({"type":"approval/asked","time":now-2600,"data":{"id":"a","toolName":"Bash"}})
            scanner.update({"deepseek"})
            self.assertIn(b"|4|Desk", wb.snapshot())
            append({"type":"approval/decided","time":now-2200,"data":{"id":"a","outcome":"allowed-once"}})
            scanner.update({"deepseek"})
            self.assertIn(b"|7|Desk", wb.snapshot())
            append({"type":"tool/result","time":now-1800,"data":{"error":{"code":"TOOL_FAILED"}}})
            scanner.update({"deepseek"})
            self.assertIn(b"|6|Desk", wb.snapshot())
            append({"type":"turn/end","time":now-1000,"data":{"reason":{"kind":"completed"}}})
            with file.open("ab") as stream:
                stream.write(b"\x28\xb5\x2f\xfd")
            scanner.update({"deepseek"})
            self.assertIn(b"|5|Desk", wb.snapshot())

    def test_equal_priority_slots_include_distinct_clients(self):
        for client in wb.CLIENTS:
            wb.record(client, "first", "A", "done")
        for i in range(5):
            wb.record("codex", str(i), "B", "done")
        rows=wb.visible_sessions()
        self.assertEqual(len(rows),9)
        self.assertEqual({row[0] for row in rows[:6]}, {0,1,2,3})
        wire=wb.snapshot(rows).splitlines()
        self.assertEqual({field[:1] for field in wire[1].split(b"\t")[1:]},{b"0",b"1",b"2",b"3"})
        pages=wire[2:]
        self.assertEqual([p.split(b"\t")[0] for p in pages],[b"PNW2 1/9",b"PNW2 2/9"])
        self.assertEqual([p.count(b"\t") for p in pages],[6,3])

    def test_filter_applies_to_hooks_and_wire_and_persists(self):
        wb.record("codex", "1", "Book", "testing")
        wb.record("antigravity", "1", "Desk", "waiting")
        wb.set_enabled("codex", False)
        wb.observe("codex", {"session_id":"1", "cwd":"/books"}, "Stop")
        self.assertEqual(wb.enabled_clients(), set(wb.CLIENTS)-{"codex"})
        self.assertNotIn(b"Book", wb.snapshot())
        self.assertIn(b"|4|Desk", wb.snapshot())
        wb.set_enabled("codex", True)
        wb.record("codex","1","Book","reading")
        self.assertIn(b"|8|Book", wb.snapshot())

    def test_merging_preserves_other_rules_and_is_idempotent(self):
        for name, initial in (("codex", {"hooks":{"Stop":[{"hooks":[{"command":"keep"}]}]}}),
                              ("antigravity", {"existing":{"enabled":False}})):
            path = self.root/(name+".json")
            path.write_text(json.dumps(initial), encoding="utf8")
            backup = wb.install_hooks(name, path)
            self.assertEqual(json.loads(backup.read_text()), initial)
            merged = json.loads(path.read_text())
            if name == "codex":
                self.assertEqual(merged["hooks"]["Stop"][0], initial["hooks"]["Stop"][0])
            else:
                self.assertEqual(merged["existing"], initial["existing"])
            self.assertIsNone(wb.install_hooks(name, path))

    def test_codex_long_open_file_uses_event_time_and_finishes(self):
        home = self.root/".codex"
        path = home/"sessions"/"current.jsonl"
        path.parent.mkdir(parents=True)
        with closing(sqlite3.connect(home/"state_5.sqlite")) as db, db:
            db.execute("create table threads(id, cwd, rollout_path, archived, thread_source, updated_at)")
            db.execute("insert into threads values (?,?,?,0,'user',1)", ("a", "/work/Reader", str(path)))
        scanner = RuntimeStatus(self.root, home)
        def write(event):
            now = datetime.datetime.now(datetime.timezone.utc).isoformat()
            with path.open("a", encoding="utf8") as f:
                f.write(json.dumps(dict(timestamp=now, type="event_msg", payload=dict(type=event)))+"\n")
            os.utime(path, (1,1))
        write("task_started")
        scanner.update({"codex"})
        self.assertIn(b"|1|Reader", wb.snapshot())
        write("task_complete")
        scanner.update({"codex"})
        self.assertIn(b"|5|Reader", wb.snapshot())

    def test_antigravity_needs_real_status_and_preserves_event_age(self):
        root = self.root/".gemini"/"antigravity-cli"
        root.mkdir(parents=True)
        with closing(sqlite3.connect(root/"conversation_summaries.db")) as db, db:
            db.execute("create table conversation_summaries(conversation_id,workspace_uris,status,"
                       "not_fully_idle,killed,last_modified_time,parent_conversation_id)")
            now = datetime.datetime.now(datetime.timezone.utc).isoformat()
            db.execute("insert into conversation_summaries values (?,?,?,?,?,?,?)",
                       ("a", '["file:///dev/Desk"]', "CASCADE_RUN_STATUS_RUNNING", 1, 0, now, ""))
            db.execute("insert into conversation_summaries values (?,?,?,?,?,?,?)",
                       ("b", '["file:///dev/Old"]', "CASCADE_RUN_STATUS_IDLE", 0, 0, "2020-01-01T00:00:00Z", ""))
        scanner = RuntimeStatus(self.root, self.root/"codex")
        scanner.update({"antigravity"})
        rows=wb.visible_sessions()
        self.assertEqual([(row[2],row[3]) for row in rows],[(7,"Desk")])
        scanner.update({"antigravity"})
        self.assertEqual(rows,wb.visible_sessions())
        wb.record("antigravity","a","Desk","done")
        wb.record("antigravity","a","Desk","idle",observed_at=time.time()+1)
        self.assertIn(b"|5|Desk",wb.snapshot())
