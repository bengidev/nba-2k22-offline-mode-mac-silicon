"""Unit tests for Offline MyCAREER badge commit hook, signatures, and persistence."""

from __future__ import annotations

import re
import struct
import sys
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
STUDIO_DIR = REPO_ROOT / "studio"
if str(STUDIO_DIR) not in sys.path:
    sys.path.insert(0, str(STUDIO_DIR))

import nba2k22_studio as studio  # noqa: E402


def _va_to_file_offset(exe_data: bytes, va: int) -> int | None:
    pe_off = struct.unpack_from("<I", exe_data, 0x3C)[0]
    num_sec = struct.unpack_from("<H", exe_data, pe_off + 6)[0]
    opt_sz = struct.unpack_from("<H", exe_data, pe_off + 20)[0]
    image_base = struct.unpack_from("<Q", exe_data, pe_off + 48)[0]
    sec_off = pe_off + 24 + opt_sz
    for idx in range(num_sec):
        entry = sec_off + idx * 40
        vsz, sec_va, rsz, rptr = struct.unpack_from("<IIII", exe_data, entry + 8)
        start_va = image_base + sec_va
        span = max(vsz, rsz)
        if start_va <= va < start_va + span:
            return rptr + (va - start_va)
    return None


class BadgePersistenceTests(unittest.TestCase):
    def test_badge_offsets_and_signature_constants(self) -> None:
        offsets_h = (REPO_ROOT / "bridge_src" / "bridge_offsets.h").read_text(encoding="utf-8")

        m_cd = re.search(r"#define\s+OFF_CD_BADGE_LEVELS\s+0x([0-9A-Fa-f]+)U?", offsets_h)
        self.assertIsNotNone(m_cd, "Missing OFF_CD_BADGE_LEVELS")
        self.assertEqual(int(m_cd.group(1), 16), 0x17A00)

        m_pd = re.search(r"#define\s+PLAYERDATA_BADGE_MIN_SIZE\s+0x([0-9A-Fa-f]+)U?", offsets_h)
        self.assertIsNotNone(m_pd, "Missing PLAYERDATA_BADGE_MIN_SIZE")
        self.assertGreaterEqual(int(m_pd.group(1), 16), 0x4E3)

        sig_specs = [
            ("ADDR_BADGE_PROCESS_LEVEL_CHANGES", "SIG_BADGE_PROCESS_LEVEL_CHANGES"),
            ("ADDR_BADGE_SET_LEVEL", "SIG_BADGE_SET_LEVEL"),
            ("ADDR_BADGE_SET_PD_LEVEL", "SIG_BADGE_SET_PD_LEVEL"),
            ("ADDR_PD_GET_BADGE_LEVEL", "SIG_PD_GET_BADGE_LEVEL"),
            ("ADDR_SYNC_PROG_TO_PD", "SIG_SYNC_PROG_TO_PD"),
        ]

        parsed: list[tuple[str, int, bytes]] = []
        for addr_name, sig_name in sig_specs:
            m_addr = re.search(
                rf"#define\s+{addr_name}\s+0x([0-9A-Fa-f]+)(?:ULL|UL|U)?",
                offsets_h,
            )
            self.assertIsNotNone(m_addr, f"Missing {addr_name}")
            va = int(m_addr.group(1), 16)

            m_len = re.search(rf"#define\s+{sig_name}_LEN\s+(\d+)", offsets_h)
            self.assertIsNotNone(m_len, f"Missing {sig_name}_LEN")
            sig_len = int(m_len.group(1))

            m_arr = re.search(
                rf"static const uint8_t {sig_name}\[{sig_name}_LEN\]\s*=\s*\{{(.*?)\}};",
                offsets_h,
                re.S,
            )
            self.assertIsNotNone(m_arr, f"Missing byte array for {sig_name}")
            byte_strs = re.findall(r"0x([0-9A-Fa-f]{2})", m_arr.group(1))
            sig_bytes = bytes(int(b, 16) for b in byte_strs)
            self.assertEqual(len(sig_bytes), sig_len, f"Length mismatch in {sig_name}")
            parsed.append((addr_name, va, sig_bytes))

        exe_path = REPO_ROOT / "NBA 2K22" / "NBA2K22.exe"
        if not exe_path.is_file():
            self.skipTest("NBA2K22.exe not present locally")

        exe_data = exe_path.read_bytes()
        for addr_name, va, sig_bytes in parsed:
            foff = _va_to_file_offset(exe_data, va)
            self.assertIsNotNone(foff, f"VA {hex(va)} for {addr_name} not mapped in PE")
            actual = exe_data[foff : foff + len(sig_bytes)]
            self.assertEqual(
                actual,
                sig_bytes,
                f"Binary signature mismatch for {addr_name} @ {hex(va)}",
            )

    def test_bridge_core_hooks_persistence_and_guards(self) -> None:
        c_src = (REPO_ROOT / "bridge_src" / "bridge_core.c").read_text(encoding="utf-8")
        for token in (
            "ADDR_BADGE_PROCESS_LEVEL_CHANGES",
            "Hook_ProcessBadgeLevelChanges",
            "InstallBadgeCommitHook",
            "offline_badges.txt",
            "ADDR_PTR_MODE_CTX",
            "0x1180U",
            "MarkMyPlayerUserDataDirtySafe",
            "g_ud_dirty_req",
            "MaintainOfflineBadgesMainThread",
            "hook_badge_commit_ok",
        ):
            self.assertIn(token, c_src, f"Missing {token!r} in bridge_core.c")

    def test_studio_displays_badge_commit_status(self) -> None:
        html = studio.HTML_PAGE
        for token in ("commit_hook_ok", "equipped_count", "equipped_pts"):
            self.assertIn(token, html, f"Missing {token!r} in studio.HTML_PAGE")


if __name__ == "__main__":
    unittest.main()
