#!/usr/bin/env python3
"""Read-only StoryScene metadata extractor for NBA 2K22.

Reads NBA 2K22/NBA2K22.exe and NBA 2K22/manifest to produce studio/scenes_catalog.json:
- All scene IDs (0..3707) from the StoryScene hash table (0x14259ca10) matched via
  exact standard CRC32 against literal strings present in NBA2K22.exe.
- All CAREER_NBA2K22_* story trigger event names present in NBA2K22.exe.
- Summary counts from manifest for local story assets.
"""

from __future__ import annotations

import json
import re
import struct
import zlib
from pathlib import Path

BASE_VA = 0x140000000
HASH_TABLE_VA = 0x14259CA10
HASH_TABLE_COUNT = 3708  # 0..0xe7b


def va_to_raw(data: bytes, target_va: int) -> int | None:
    pe_off = struct.unpack_from("<I", data, 0x3C)[0]
    num_sec = struct.unpack_from("<H", data, pe_off + 6)[0]
    opt_sz = struct.unpack_from("<H", data, pe_off + 20)[0]
    sec_off = pe_off + 24 + opt_sz
    for i in range(num_sec):
        o = sec_off + i * 40
        vsz, va, rsz, ra = struct.unpack_from("<IIII", data, o + 8)
        sva = BASE_VA + va
        if sva <= target_va < sva + max(vsz, rsz):
            return ra + (target_va - sva)
    return None


def classify_scene(name: str) -> str:
    if name.startswith("PER_PRC_"):
        return "Press Conference"
    if name.startswith("PER_SCR_"):
        return "Locker Room / Scripted"
    if name.startswith("PER_NBA_"):
        return "NBA Career"
    if name.startswith("PER_LPR_"):
        return "Postgame / Locker Room"
    if name.startswith("PER_MIL_"):
        return "Milestones"
    if name.startswith("PER_CTY_") or name.startswith("CTY_"):
        return "City / Draft / Office"
    if name.startswith("AMB_"):
        return "Ambient / Tunnel / Entry"
    if name.startswith("CAREER_NBA2K22_"):
        return "Career Story Event"
    return "StoryScene"


def main() -> None:
    root = Path(__file__).resolve().parent.parent
    exe_path = root / "NBA 2K22" / "NBA2K22.exe"
    manifest_path = root / "NBA 2K22" / "manifest"
    out_path = Path(__file__).resolve().parent / "scenes_catalog.json"

    data = exe_path.read_bytes()
    table_raw = va_to_raw(data, HASH_TABLE_VA)
    if table_raw is None:
        raise RuntimeError(f"Could not map hash table VA {hex(HASH_TABLE_VA)}")

    hashes = list(struct.unpack_from(f"<{HASH_TABLE_COUNT}I", data, table_raw))
    hash_to_ids: dict[int, list[int]] = {}
    for idx, h in enumerate(hashes):
        hash_to_ids.setdefault(h, []).append(idx)

    # Match exact ASCII identifiers against the 3708-entry CRC32 hash table
    all_strs = set(re.findall(rb"[A-Za-z0-9_./:-]{4,100}", data))
    id_to_names: dict[int, list[str]] = {}
    for raw_b in all_strs:
        h = zlib.crc32(raw_b) & 0xFFFFFFFF
        if h in hash_to_ids:
            s = raw_b.decode("ascii", "ignore")
            for sid in hash_to_ids[h]:
                if sid > 0:
                    id_to_names.setdefault(sid, []).append(s)

    scenes = []
    for sid in sorted(id_to_names):
        names = sorted(set(id_to_names[sid]))
        primary = names[0]
        scenes.append(
            {
                "id": sid,
                "name": primary,
                "aliases": names[1:],
                "hash": f"0x{hashes[sid]:08x}",
                "category": classify_scene(primary),
            }
        )

    career_events = sorted(
        set(
            m.decode("ascii", "ignore")
            for m in re.findall(rb"CAREER_NBA2K22_[A-Za-z0-9_]+", data)
        )
    )

    story_assets_count = 0
    story_audio_count = 0
    if manifest_path.exists():
        with manifest_path.open("r", errors="ignore") as mf:
            for line in mf:
                if "story/" in line or "storyscene" in line.lower():
                    story_assets_count += 1
                    if "story/audio/" in line:
                        story_audio_count += 1

    catalog = {
        "max_scene_id": HASH_TABLE_COUNT - 1,
        "matched_scene_count": len(scenes),
        "career_event_count": len(career_events),
        "manifest_story_assets": story_assets_count,
        "manifest_story_audio_wavs": story_audio_count,
        "scenes": scenes,
        "career_events": career_events,
    }
    out_path.write_text(json.dumps(catalog, indent=2), encoding="utf-8")
    print(
        f"Wrote {out_path}: {len(scenes)} matched scenes (1..{HASH_TABLE_COUNT - 1}), "
        f"{len(career_events)} CAREER_NBA2K22_* events, {story_assets_count} manifest story assets."
    )


if __name__ == "__main__":
    main()
