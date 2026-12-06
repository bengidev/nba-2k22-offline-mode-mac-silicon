"""Unit tests for Studio 99 OVR / Max All controls and command IPC serialization."""

from __future__ import annotations

import json
import sys
import tempfile
import threading
import unittest
from http.server import ThreadingHTTPServer
from pathlib import Path
from unittest import mock
from urllib.request import Request, urlopen

REPO_ROOT = Path(__file__).resolve().parent.parent
STUDIO_DIR = REPO_ROOT / "studio"
if str(STUDIO_DIR) not in sys.path:
    sys.path.insert(0, str(STUDIO_DIR))

import nba2k22_studio as studio  # noqa: E402


class StudioOvrTests(unittest.TestCase):
    def test_html_contains_ovr_and_badge_controls(self) -> None:
        html = studio.HTML_PAGE
        for token in (
            "chkMaxAllOvr",
            "chkMaxAllUnlockCaps",
            "runMaxAll",
            "set_ovr_99",
            "statOVR",
            "ovrLiveInfo",
            "autoMaxBadges",
            "max_badges_auto",
            "inBExtra",
        ):
            self.assertIn(token, html, f"Missing UI token {token!r}")

    def test_command_ipc_and_offline_config(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            bdir = Path(tmp)
            cfg_path = bdir / "bridge_config.json"
            cmd_path = bdir / "cmd.json"
            state_path = bdir / "state.json"

            with (
                mock.patch.object(studio, "BRIDGE_DIR", bdir),
                mock.patch.object(studio, "CFG_PATH", cfg_path),
                mock.patch.object(studio, "CMD_PATH", cmd_path),
                mock.patch.object(studio, "STATE_PATH", state_path),
                mock.patch.object(studio, "_LAST_SEQ", 0),
            ):
                server = ThreadingHTTPServer(("127.0.0.1", 0), studio.StudioHandler)
                server.bridge_dir = bdir  # type: ignore[attr-defined]
                thread = threading.Thread(target=server.serve_forever, daemon=True)
                thread.start()
                try:
                    port = server.server_address[1]
                    base_url = f"http://127.0.0.1:{port}"

                    req1 = Request(
                        f"{base_url}/api/command",
                        data=json.dumps({
                            "action": "max_all",
                            "include_ovr": 0,
                            "unlock_all_caps": 0,
                        }).encode("utf-8"),
                        headers={"Content-Type": "application/json"},
                        method="POST",
                    )
                    with urlopen(req1, timeout=5) as resp1:
                        res1 = json.loads(resp1.read().decode("utf-8"))
                    self.assertTrue(res1["ok"])
                    self.assertEqual(res1["seq"], 1)

                    written1 = json.loads(cmd_path.read_text(encoding="utf-8"))
                    self.assertEqual(written1["action"], "max_all")
                    self.assertEqual(written1["include_ovr"], 0)
                    self.assertEqual(written1["unlock_all_caps"], 0)
                    self.assertEqual(written1["seq"], 1)

                    cfg_after_1 = json.loads(cfg_path.read_text(encoding="utf-8"))
                    self.assertEqual(cfg_after_1["max_all_include_ovr"], 0)

                    req2 = Request(
                        f"{base_url}/api/command",
                        data=json.dumps({
                            "action": "max_all",
                            "include_ovr": 1,
                            "unlock_all_caps": 1,
                        }).encode("utf-8"),
                        headers={"Content-Type": "application/json"},
                        method="POST",
                    )
                    with urlopen(req2, timeout=5) as resp2:
                        res2 = json.loads(resp2.read().decode("utf-8"))
                    self.assertTrue(res2["ok"])
                    self.assertEqual(res2["seq"], 2)

                    written2 = json.loads(cmd_path.read_text(encoding="utf-8"))
                    self.assertEqual(written2["action"], "max_all")
                    self.assertEqual(written2["include_ovr"], 1)
                    self.assertEqual(written2["unlock_all_caps"], 1)
                    self.assertEqual(written2["seq"], 2)

                    cfg_after_2 = json.loads(cfg_path.read_text(encoding="utf-8"))
                    self.assertEqual(cfg_after_2["max_all_include_ovr"], 1)

                    req3 = Request(
                        f"{base_url}/api/command",
                        data=json.dumps({
                            "action": "set_ovr_99",
                            "unlock_all_caps": 1,
                        }).encode("utf-8"),
                        headers={"Content-Type": "application/json"},
                        method="POST",
                    )
                    with urlopen(req3, timeout=5) as resp3:
                        res3 = json.loads(resp3.read().decode("utf-8"))
                    self.assertTrue(res3["ok"])
                    self.assertEqual(res3["seq"], 3)

                    written3 = json.loads(cmd_path.read_text(encoding="utf-8"))
                    self.assertEqual(written3["action"], "set_ovr_99")
                    self.assertEqual(written3["unlock_all_caps"], 1)
                    self.assertEqual(written3["seq"], 3)

                    req4 = Request(
                        f"{base_url}/api/command",
                        data=json.dumps({"action": "max_badges_auto"}).encode("utf-8"),
                        headers={"Content-Type": "application/json"},
                        method="POST",
                    )
                    with urlopen(req4, timeout=5) as resp4:
                        res4 = json.loads(resp4.read().decode("utf-8"))
                    self.assertTrue(res4["ok"])
                    self.assertEqual(res4["seq"], 4)

                    written4 = json.loads(cmd_path.read_text(encoding="utf-8"))
                    self.assertEqual(written4["action"], "max_badges_auto")
                    self.assertEqual(written4["seq"], 4)
                finally:
                    server.shutdown()
                    server.server_close()
                    thread.join(timeout=2)


if __name__ == "__main__":
    unittest.main()
