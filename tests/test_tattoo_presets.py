"""Unit tests for NBA 2K22 dense tattoo preset packs and quantization helpers."""

from __future__ import annotations

import math
from pathlib import Path
import sys
import unittest

REPO_ROOT = Path(__file__).resolve().parent.parent
STUDIO_DIR = REPO_ROOT / "studio"
if str(STUDIO_DIR) not in sys.path:
    sys.path.insert(0, str(STUDIO_DIR))

import tattoo_presets as tp  # noqa: E402

EXPECTED_SCOPE_COUNTS = {
    "upper_body": 65,
    "full_body": 95,
    "sleeves_only": 30,
    "legs_addon": 30,
}


class TattooPresetsTests(unittest.TestCase):
    def test_all_presets_and_scopes_valid(self) -> None:
        self.assertEqual(len(tp.TATTOO_PRESETS), 8)
        self.assertEqual(set(tp.TATTOO_PRESET_SCOPES.keys()), set(EXPECTED_SCOPE_COUNTS.keys()))
        tp.validate_all_presets()

        for preset_meta in tp.TATTOO_PRESETS:
            pid = preset_meta["id"]
            for scope_key, expected_count in EXPECTED_SCOPE_COUNTS.items():
                resolved = tp.get_tattoo_preset(pid, scope=scope_key)
                self.assertEqual(resolved["slot_count"], expected_count, f"{pid}/{scope_key}")
                self.assertLessEqual(len(resolved["tattoos"]), tp.MAX_TATTOO_SLOTS)
                tp.validate_preset_layout(pid, scope=scope_key)

                for idx, entry in enumerate(resolved["tattoos"]):
                    tid = int(entry["tattoo_id"])
                    self.assertIn(tid, tp.NBA2K22_ART_CATALOG, f"{pid}/{scope_key} slot {idx}")
                    self.assertNotIn(tid, (0, 143, 1133, 1134, 1135, 1136))
                    zid = tp.resolve_tattoo_zone(entry["zone"])
                    self.assertIn(zid, tp.ZONE_NAMES)
                    self.assertTrue(-1.0 <= float(entry["x"]) <= 1.0)
                    self.assertTrue(-1.0 <= float(entry["y"]) <= 1.0)
                    self.assertTrue(tp.MIN_SCALE <= float(entry["scale"]) <= tp.MAX_SCALE)
                    self.assertTrue(math.isfinite(float(entry["rotation"])))

    def test_quantization_helpers_match_nba2k22_formulas(self) -> None:
        # Positions clamp cleanly in [-1.0, 1.0]
        self.assertAlmostEqual(tp.quantize_coord(0.0), 128.0 / 255.0 * 2.0 - 1.0, places=6)
        self.assertEqual(tp.quantize_coord(-2.0), -1.0)
        self.assertEqual(tp.quantize_coord(2.0), 1.0)

        # Scales clamp cleanly in [0.1, 5.0]
        self.assertAlmostEqual(tp.quantize_scale(0.0), tp.MIN_SCALE, places=6)
        self.assertAlmostEqual(tp.quantize_scale(10.0), tp.MAX_SCALE, places=6)
        qs = tp.quantize_scale(0.40)
        self.assertTrue(0.38 <= qs <= 0.42)

        # Rotations wrap into [0, 360)
        self.assertEqual(tp.quantize_rotation(0.0), 0.0)
        r90 = tp.quantize_rotation(90.0)
        self.assertTrue(88.0 <= r90 <= 92.0)
        self.assertTrue(0.0 <= tp.quantize_rotation(-45.0) < 360.0)

    def test_style_filtering_and_pack_serialization(self) -> None:
        all_presets = tp.list_tattoo_presets()
        self.assertEqual(len(all_presets), 8)

        grey = tp.list_tattoo_presets(style="greyscale")
        color = tp.list_tattoo_presets(style="color")
        black = tp.list_tattoo_presets(style="blackwork")
        self.assertEqual(len(grey), 4)
        self.assertEqual(len(color), 3)
        self.assertEqual(len(black), 1)

        preset = tp.get_tattoo_preset("japanese_irezumi_color", scope="legs_addon")
        self.assertFalse(preset["default_replace"])
        text = tp.format_tattoo_pack_file(
            preset["tattoos"],
            preset["id"],
            scope="legs_addon",
            replace=False,
        )
        lines = text.strip().splitlines()
        self.assertEqual(lines[0], "# preset=japanese_irezumi_color")
        self.assertEqual(lines[1], "# scope=legs_addon")
        self.assertEqual(lines[2], "# replace=0")
        data_lines = [ln for ln in lines if not ln.startswith("#")]
        self.assertEqual(len(data_lines), 30)
        for ln in data_lines:
            parts = ln.split()
            self.assertEqual(len(parts), 7)
            zid = int(parts[0])
            tid = int(parts[1])
            x, y, sx, sy, rot = (float(v) for v in parts[2:])
            self.assertIn(zid, (4, 5))
            self.assertIn(tid, tp.NBA2K22_ART_CATALOG)
            self.assertTrue(-1.0 <= x <= 1.0 and -1.0 <= y <= 1.0)
            self.assertTrue(tp.MIN_SCALE <= sx <= tp.MAX_SCALE and tp.MIN_SCALE <= sy <= tp.MAX_SCALE)
            self.assertTrue(0.0 <= rot < 360.0)


if __name__ == "__main__":
    unittest.main()
