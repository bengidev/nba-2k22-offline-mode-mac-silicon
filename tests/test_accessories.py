"""Unit tests for NBA 2K22 Accessories & Gear catalog, C bitfield sync, and Studio API."""

from __future__ import annotations

import json
import re
import sys
import tempfile
import threading
import unittest
from http.server import ThreadingHTTPServer
from pathlib import Path
from unittest import mock
from urllib.error import HTTPError
from urllib.request import Request, urlopen

REPO_ROOT = Path(__file__).resolve().parent.parent
STUDIO_DIR = REPO_ROOT / "studio"
if str(STUDIO_DIR) not in sys.path:
    sys.path.insert(0, str(STUDIO_DIR))

import accessories_catalog as ac  # noqa: E402
import nba2k22_studio as studio  # noqa: E402


class AccessoriesTests(unittest.TestCase):
    def test_bitfields_non_overlapping_and_verified_offsets(self) -> None:
        self.assertEqual(len(ac.ACCESSORY_FIELDS), 79)
        seen_bits: dict[int, str] = {}
        for f in ac.ACCESSORY_FIELDS:
            off = int(f["offset"])
            sb = int(f["startbit"])
            sz = int(f["size"])
            self.assertTrue(0 <= sb <= 7, f["key"])
            self.assertTrue(1 <= sz <= 24, f["key"])
            end_byte = (off * 8 + sb + sz + 7) // 8
            self.assertLessEqual(end_byte, ac.PLAYERDATA_ACCESSORY_MIN_SIZE, f["key"])
            for bit in range(off * 8 + sb, off * 8 + sb + sz):
                self.assertNotIn(bit, seen_bits, f"Bit overlap at 0x{bit // 8:x}.{bit % 8}")
                seen_bits[bit] = f["key"]

        expected = {
            "HEADBAND": (0x2F3, 4, 4),
            "PREGAME_OUTFIT": (0x369, 4, 2),
            "LEFT_ARM": (0x155, 2, 5),
            "LEFT_ELBOW": (0x158, 0, 4),
            "RIGHT_ARM": (0x156, 5, 5),
            "RIGHT_ELBOW": (0x159, 2, 4),
            "SHORTS": (0x167, 6, 2),
            "LEFT_ANKLE": (0x165, 4, 3),
            "RIGHT_ANKLE": (0x166, 5, 3),
            "SHOE_LOCKED_VENDOR": (0x147, 2, 6),
            "SHOE_HOME": (0x144, 0, 13),
            "SHOE_AWAY": (0x145, 5, 13),
            "SOCK_LENGTH_HOME": (0x131, 3, 3),
            "SHORTS_LENGTH": (0x369, 6, 4),
        }
        for key, (off, sb, sz) in expected.items():
            f = ac.FIELD_BY_KEY[key]
            self.assertEqual((f["offset"], f["startbit"], f["size"]), (off, sb, sz), key)

        # CAREERMODE_ARCHETYPE occupies PLAYERDATA + 0x368 bits 7..11 (byte 0x368.7..0x369.3).
        archetype_bits = range(0x368 * 8 + 7, 0x368 * 8 + 12)
        for bit in archetype_bits:
            self.assertNotIn(
                bit,
                seen_bits,
                f"Accessory bitfield overlaps CAREERMODE_ARCHETYPE at 0x{bit // 8:x}.{bit % 8}",
            )

    def test_c_table_matches_python_catalog_exactly(self) -> None:
        c_src = (REPO_ROOT / "bridge_src" / "bridge_core.c").read_text(encoding="utf-8")
        m = re.search(
            r"static const AccFieldDesc kAccFields\[ACC_FIELD_COUNT\] = \{(.*?)\};",
            c_src,
            re.S,
        )
        self.assertIsNotNone(m, "Missing kAccFields in bridge_core.c")
        rows = re.findall(
            r'\{"([A-Z0-9_]+)",\s*0x([0-9A-Fa-f]+)U,\s*(\d+)U,\s*(\d+)U,\s*(\d+)U,\s*([01])U\}',
            m.group(1),
        )
        self.assertEqual(len(rows), len(ac.ACCESSORY_FIELDS))
        for (c_name, c_off, c_sb, c_sz, c_max, c_clr), py_f in zip(rows, ac.ACCESSORY_FIELDS):
            self.assertEqual(c_name, py_f["key"])
            self.assertEqual(int(c_off, 16), py_f["offset"], c_name)
            self.assertEqual(int(c_sb), py_f["startbit"], c_name)
            self.assertEqual(int(c_sz), py_f["size"], c_name)
            self.assertEqual(int(c_max), py_f["max_val"], c_name)
            self.assertEqual(int(c_clr), 1 if py_f["clearable"] else 0, c_name)

    def test_presets_and_file_roundtrip(self) -> None:
        self.assertEqual(len(ac.ACCESSORY_PRESETS), 5)
        for preset in ac.ACCESSORY_PRESETS:
            clean = ac.validate_accessory_values(preset["values"])
            self.assertGreater(len(clean), 0)

        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp) / "offline_accessories.txt"
            vals = ac.get_preset_values("pro_shooter")
            p.write_text(
                ac.format_accessories_file(vals, preset="pro_shooter", auto_apply=False),
                encoding="utf-8",
            )
            preset_id, auto_apply, parsed = ac.parse_accessories_file(p)
            self.assertEqual(preset_id, "pro_shooter")
            self.assertFalse(auto_apply)
            self.assertEqual(parsed, vals)

    def test_html_contains_accessories_tab_controls(self) -> None:
        html = studio.HTML_PAGE
        for token in (
            "tabAccessories",
            "wardrobeStatusBanner",
            "wardrobeEquippedContainer",
            "wardrobeCatalogList",
            "wardrobeSearch",
            "wardrobeSlotFilter",
            "wardrobeTargetCloset",
            "chkWardrobeAutoUnlock",
            "chkNeighborhoodGuard",
            "chkAutoUnlockWardrobe",
            "nbhGuardStatus",
            "accStatusBanner",
            "accPresetsGrid",
            "accGroupsContainer",
            "chkAccAutoApply",
            "applyAccessories",
            "refreshAccessoriesLive",
            "mirrorLeftToRight",
            "setEquippedAlways",
            "clearAllAccessories",
        ):
            self.assertIn(token, html, f"Missing Studio UI token {token!r}")

    def test_wardrobe_catalog_helpers_and_validation(self) -> None:
        self.assertEqual(ac.parse_hex_u32("0x1234abcd"), 0x1234ABCD)
        self.assertEqual(ac.parse_hex_u32(42), 42)
        with self.assertRaises(ValueError):
            ac.parse_hex_u32(0)
        with self.assertRaises(ValueError):
            ac.parse_hex_u32(True)
        with self.assertRaises(ValueError):
            ac.parse_hex_u32("not_hex")

        self.assertEqual(ac.validate_closet_index(-1), -1)
        self.assertEqual(ac.validate_closet_index("4"), 4)
        with self.assertRaises(ValueError):
            ac.validate_closet_index(8)

        cmd_txt = ac.format_wardrobe_cmd_file(crc=0xAABBCCDD, closet=4)
        self.assertEqual(cmd_txt, "closet=4\ncrc=0xAABBCCDD\n")
        cmd_un = ac.format_wardrobe_cmd_file(slot_crc=0x887E5D40, closet=-1)
        self.assertEqual(cmd_un, "closet=-1\nslot_crc=0x887E5D40\n")

        items = [
            {"crc": "0x00000001", "slot": 1, "shoe": False, "name": "Nike Headband", "asset": "acc_hb_nike", "cat": "S_ACC_HEADBANDS"},
            {"crc": "0x00000002", "slot": 12, "shoe": False, "name": "Jordan Shooting Sleeve", "asset": "acc_larm_mj", "cat": "S_ACC_L_ARM_WEAR"},
            {"crc": "0x00000003", "slot": 0, "shoe": True, "name": "Air Jordan 11 Bred", "asset": "shoe_aj11_bred", "cat": "SHOE_NBA_JORDAN"},
            {"crc": "0x00000004", "slot": 1, "shoe": False, "name": "Tie Headband Black", "asset": "acc_hb_tie", "cat": "S_ACC_HEADBANDS"},
        ]
        res_all = ac.filter_wardrobe_items(items)
        self.assertEqual(res_all["total"], 4)
        self.assertEqual(res_all["filtered"], 4)
        self.assertEqual(res_all["slot_counts"]["1"], 2)
        self.assertEqual(res_all["slot_counts"]["shoes"], 1)

        res_hb = ac.filter_wardrobe_items(items, query="headband black", slot="1")
        self.assertEqual(res_hb["filtered"], 1)
        self.assertEqual(res_hb["items"][0]["crc"], "0x00000004")

        res_shoe = ac.filter_wardrobe_items(items, slot="shoes")
        self.assertEqual(res_shoe["filtered"], 1)
        self.assertEqual(res_shoe["items"][0]["crc"], "0x00000003")

        res_page = ac.filter_wardrobe_items(items, offset=1, limit=2)
        self.assertEqual(len(res_page["items"]), 2)
        self.assertEqual([x["crc"] for x in res_page["items"]], ["0x00000002", "0x00000003"])

    def test_humanize_wardrobe_name_and_raw_iff_filter(self) -> None:
        self.assertEqual(
            ac.humanize_wardrobe_name(
                "store/thumbnails/ACC_ARMSLEEVE_FULL_CAMO_ABSTRACT_BLUPUR_LEFT.iff",
                "acc_armsleeve_full_camo_abstract_blupur_left",
            ),
            "Armsleeve Full Camo Abstract Blupur Left",
        )
        self.assertEqual(
            ac.humanize_wardrobe_name(
                "shoes/win64/thumbnail/shoe_2029_led.0d797261-2808-84d3-87b5-9f9733cf55c8.iff",
                "shoes/win64/data/shoe_2029_led.bd94f423-1d14-b582-dc84-00f426aa67b1.iff",
            ),
            "Shoe 2029 Led",
        )
        self.assertEqual(
            ac.humanize_wardrobe_name("Kobe 6 Grinch", "shoe_kobe6_grinch"),
            "Kobe 6 Grinch",
        )

        raw_items = [
            {
                "crc": "0x965A194F",
                "slot": 6,
                "shoe": False,
                "name": "store/thumbnails/ACC_ARMSLEEVE_FULL_CAMO_ABSTRACT_BLUPUR_LEFT.iff",
                "asset": "acc_armsleeve_full_camo_abstract_blupur_left",
                "cat": "White",
            },
            {
                "crc": "0x81CAABC3",
                "slot": 23,
                "shoe": True,
                "name": "shoes/win64/data/shoe_2029_led.bd94f423-1d14-b582-dc84-00f426aa67b1.iff",
                "asset": "shoes/win64/data/shoe_2029_led.bd94f423-1d14-b582-dc84-00f426aa67b1.iff",
                "cat": "zos9",
            },
        ]
        res = ac.filter_wardrobe_items(raw_items, query="armsleeve blupur")
        self.assertEqual(res["filtered"], 1)
        self.assertEqual(res["items"][0]["display_name"], "Armsleeve Full Camo Abstract Blupur Left")
        self.assertEqual(res["items"][0]["name"], "Armsleeve Full Camo Abstract Blupur Left")
        res_shoe = ac.filter_wardrobe_items(raw_items, query="shoe 2029 led", slot="shoes")
        self.assertEqual(res_shoe["filtered"], 1)
        self.assertEqual(res_shoe["items"][0]["display_name"], "Shoe 2029 Led")
        self.assertEqual(res_shoe["items"][0]["name"], "Shoe 2029 Led")

    def test_studio_wardrobe_http_endpoints(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            bdir = Path(tmp)
            cfg_path = bdir / "bridge_config.json"
            cmd_path = bdir / "cmd.json"
            state_path = bdir / "state.json"

            studio.write_json_atomic(
                bdir / "wardrobe_catalog.json",
                {
                    "ok": True,
                    "items": [
                        {"crc": "0xAABBCC01", "slot": 1, "shoe": False, "name": "Classic Headband", "asset": "hb_classic", "cat": "S_ACC_HEADBANDS"},
                        {"crc": "0xAABBCC02", "slot": 0, "shoe": True, "name": "Kobe 6 Grinch", "asset": "shoe_kobe6", "cat": "SHOE_NBA_NIKE"},
                    ],
                    "total": 2,
                },
            )
            studio.write_json_atomic(
                bdir / "wardrobe_state.json",
                {
                    "ok": True,
                    "shoes": {"home": "shoe_kobe6", "away": "shoe_kobe6", "street": ""},
                    "closets": {"0": [{"slot_idx": 0, "slot_crc": "0x887E5D40", "item_crc": "0xAABBCC01", "flags": "0x80000000", "asset": "hb_classic"}], "1": [], "2": [], "3": [], "4": []},
                },
            )
            studio.write_json_atomic(
                state_path,
                {"wardrobe": {"sigs_ok": True, "unlocked": True, "wearable_total": 2}},
            )

            with (
                mock.patch.object(studio, "BRIDGE_DIR", REPO_ROOT / "NBA 2K22" / "nba2k22_bridge"),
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
                    base = f"http://127.0.0.1:{server.server_address[1]}"

                    with urlopen(f"{base}/api/wardrobe/state", timeout=5) as resp:
                        wst = json.loads(resp.read().decode("utf-8"))
                    self.assertTrue(wst["ok"])
                    self.assertEqual(wst["shoes"]["home"], "shoe_kobe6")
                    self.assertEqual(len(wst["closets"]["0"]), 1)

                    with urlopen(f"{base}/api/wardrobe/catalog?q=kobe&slot=shoes", timeout=5) as resp:
                        wcat = json.loads(resp.read().decode("utf-8"))
                    self.assertTrue(wcat["ok"])
                    self.assertEqual(wcat["total"], 2)
                    self.assertEqual(wcat["filtered"], 1)
                    self.assertEqual(wcat["items"][0]["crc"], "0xAABBCC02")

                    for endpoint, body, exp_action in (
                        ("/api/wardrobe/unlock", {}, "wardrobe_unlock"),
                        ("/api/wardrobe/refresh", {}, "wardrobe_refresh"),
                        ("/api/wardrobe/equip", {"crc": "0xAABBCC01", "closet": -1}, "wardrobe_equip"),
                        ("/api/wardrobe/unequip", {"slot_crc": "0x887E5D40", "closet": 0}, "wardrobe_unequip"),
                    ):
                        req = Request(
                            f"{base}{endpoint}",
                            data=json.dumps(body).encode("utf-8"),
                            headers={"Content-Type": "application/json"},
                            method="POST",
                        )
                        with urlopen(req, timeout=5) as resp:
                            res = json.loads(resp.read().decode("utf-8"))
                        self.assertTrue(res["ok"])
                        queued = json.loads(cmd_path.read_text(encoding="utf-8"))
                        self.assertEqual(queued["action"], exp_action)

                    wcmd_txt = (bdir / "wardrobe_cmd.txt").read_text(encoding="utf-8")
                    self.assertIn("closet=0", wcmd_txt)
                    self.assertIn("slot_crc=0x887E5D40", wcmd_txt)

                    req_bad = Request(
                        f"{base}/api/wardrobe/equip",
                        data=json.dumps({"crc": "0x1234", "closet": 99}).encode("utf-8"),
                        headers={"Content-Type": "application/json"},
                        method="POST",
                    )
                    with self.assertRaises(HTTPError) as ctx:
                        urlopen(req_bad, timeout=5)
                    self.assertEqual(ctx.exception.code, 400)
                finally:
                    server.shutdown()
                    server.server_close()
                    thread.join(timeout=2)

    def test_studio_accessories_http_endpoints_offline(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            bdir = Path(tmp)
            cfg_path = bdir / "bridge_config.json"
            cmd_path = bdir / "cmd.json"
            state_path = bdir / "state.json"

            with (
                mock.patch.object(studio, "BRIDGE_DIR", REPO_ROOT / "NBA 2K22" / "nba2k22_bridge"),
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
                    base = f"http://127.0.0.1:{port}"

                    with urlopen(f"{base}/api/accessories/schema", timeout=5) as resp:
                        schema = json.loads(resp.read().decode("utf-8"))
                    self.assertTrue(schema["ok"])
                    self.assertEqual(len(schema["fields"]), 79)
                    self.assertEqual(len(schema["presets"]), 5)

                    req1 = Request(
                        f"{base}/api/accessories/apply",
                        data=json.dumps({
                            "preset_id": "slasher_headband",
                            "auto_apply": True,
                            "backup": False,
                        }).encode("utf-8"),
                        headers={"Content-Type": "application/json"},
                        method="POST",
                    )
                    with urlopen(req1, timeout=5) as resp1:
                        res1 = json.loads(resp1.read().decode("utf-8"))
                    self.assertTrue(res1["ok"])
                    self.assertFalse(res1["bridge_alive"])
                    self.assertEqual(res1["preset"], "slasher_headband")
                    self.assertTrue((bdir / "offline_accessories.txt").exists())

                    with urlopen(f"{base}/api/accessories/state", timeout=5) as resp_s:
                        st1 = json.loads(resp_s.read().decode("utf-8"))
                    self.assertTrue(st1["ok"])
                    self.assertEqual(st1["active_preset"], "slasher_headband")
                    self.assertEqual(st1["values"]["HEADBAND"], 1)
                    self.assertEqual(st1["values"]["LEFT_ARM"], 19)

                    req_custom = Request(
                        f"{base}/api/accessories/apply",
                        data=json.dumps({
                            "values": {"RIGHT_ARM": 8, "SHOE_HOME": 420, "SHOE_AWAY": 421},
                            "preset": "custom",
                            "auto_apply": False,
                            "backup": False,
                        }).encode("utf-8"),
                        headers={"Content-Type": "application/json"},
                        method="POST",
                    )
                    with urlopen(req_custom, timeout=5) as resp2:
                        res2 = json.loads(resp2.read().decode("utf-8"))
                    self.assertTrue(res2["ok"])
                    self.assertEqual(res2["fields_applied"], 3)

                    with urlopen(f"{base}/api/accessories/state", timeout=5) as resp_s2:
                        st2 = json.loads(resp_s2.read().decode("utf-8"))
                    self.assertEqual(st2["values"]["SHOE_HOME"], 420)
                    self.assertEqual(st2["values"]["SHOE_AWAY"], 421)
                    self.assertFalse(st2["auto_apply"])

                    req_reset = Request(
                        f"{base}/api/accessories/reset",
                        data=json.dumps({"backup": False}).encode("utf-8"),
                        headers={"Content-Type": "application/json"},
                        method="POST",
                    )
                    with urlopen(req_reset, timeout=5) as resp3:
                        res3 = json.loads(resp3.read().decode("utf-8"))
                    self.assertTrue(res3["ok"])

                    with urlopen(f"{base}/api/accessories/state", timeout=5) as resp_s3:
                        st3 = json.loads(resp_s3.read().decode("utf-8"))
                    self.assertEqual(st3["values"]["RIGHT_ARM"], 0)
                    self.assertEqual(st3["values"]["SHOE_HOME"], 420)

                    req_bad = Request(
                        f"{base}/api/accessories/apply",
                        data=json.dumps({"values": {"HEADBAND": 99}}).encode("utf-8"),
                        headers={"Content-Type": "application/json"},
                        method="POST",
                    )
                    with self.assertRaises(HTTPError) as ctx:
                        urlopen(req_bad, timeout=5)
                    self.assertEqual(ctx.exception.code, 400)
                finally:
                    server.shutdown()
                    server.server_close()
                    thread.join(timeout=2)


if __name__ == "__main__":
    unittest.main()
