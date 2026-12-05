#!/usr/bin/env python3
"""Idempotent per-app CrossOver Bottle & VideoSettings configurator for NBA 2K22.

Strictly isolates DllOverrides under:
  [Software\\Wine\\AppDefaults\\NBA2K22.exe\\DllOverrides]
so other games in the shared bottle remain untouched.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import time
from pathlib import Path

WORKSPACE = Path(__file__).resolve().parent.parent
GAME_DIR = WORKSPACE / "NBA 2K22"
BOTTLE_NAME = os.environ.get("CROSSOVER_BOTTLE", "Windows 10 Bottle")
BOTTLE_DIR = Path(
    os.environ.get(
        "CROSSOVER_BOTTLE_DIR",
        str(Path.home() / "Library/Application Support/CrossOver/Bottles" / BOTTLE_NAME),
    )
)
USER_REG = BOTTLE_DIR / "user.reg"
VIDEO_CFG = (
    BOTTLE_DIR
    / "drive_c/users/crossover/AppData/Roaming/2K Sports/NBA 2K22/VideoSettings.cfg"
)
INITIAL_BACKUP = WORKSPACE / "backups" / "config" / "initial"
LATEST_BACKUP = WORKSPACE / "backups" / "config" / "latest"

APP_SECTION_HEADER = r"[Software\\Wine\\AppDefaults\\NBA2K22.exe\\DllOverrides]"
APP_SECTION_RE = re.compile(
    r"^\[Software\\\\Wine\\\\AppDefaults\\\\NBA2K22\.exe\\\\DllOverrides\][^\n]*\n(.*?)(?=^\[|\Z)",
    re.MULTILINE | re.DOTALL,
)
ANCHOR_RE = re.compile(r"^\[Software\\\\Wine\\\\AppDefaults\\\\", re.MULTILINE)


def desired_overrides() -> dict[str, str]:
    ov = {"dinput8": "native,builtin"}
    if (GAME_DIR / "d3d11.dll").exists():
        ov["d3d11"] = "native,builtin"
    return ov


def parse_section_kv(body: str) -> dict[str, str]:
    kv: dict[str, str] = {}
    for line in body.splitlines():
        m = re.match(r'^"([^"]+)"="([^"]*)"$', line.strip())
        if m:
            kv[m.group(1)] = m.group(2)
    return kv


def build_section_text(overrides: dict[str, str]) -> str:
    ts = int(time.time())
    lines = [f"{APP_SECTION_HEADER} {ts}"]
    for k in sorted(overrides):
        lines.append(f'"{k}"="{overrides[k]}"')
    lines.append("")
    lines.append("")
    return "\n".join(lines)


def apply_user_reg(check_only: bool) -> bool:
    if not USER_REG.exists():
        print(f"ERROR: {USER_REG} not found")
        return False

    text = USER_REG.read_text(encoding="utf-8", errors="ignore")
    target = desired_overrides()
    m = APP_SECTION_RE.search(text)
    current = parse_section_kv(m.group(1)) if m else {}

    if m and current == target:
        print(f"OK [user.reg]: AppDefaults NBA2K22.exe matches expected: {target}")
        return True

    if check_only:
        print(
            f"DRIFT [user.reg]: current={current if m else 'MISSING'}, target={target}"
        )
        return False

    LATEST_BACKUP.mkdir(parents=True, exist_ok=True)
    shutil.copy2(USER_REG, LATEST_BACKUP / "user.reg")

    new_sec = build_section_text(target)
    if m:
        updated = text[: m.start()] + new_sec.rstrip("\n") + "\n\n" + text[m.end() :].lstrip("\n")
    else:
        anchor = ANCHOR_RE.search(text)
        if anchor:
            updated = text[: anchor.start()] + new_sec + text[anchor.start() :]
        else:
            updated = text.rstrip("\n") + "\n\n" + new_sec

    tmp = USER_REG.with_suffix(".reg.tmp")
    tmp.write_text(updated, encoding="utf-8")
    tmp.replace(USER_REG)
    print(f"UPDATED [user.reg]: AppDefaults NBA2K22.exe -> {target}")
    return True


def apply_video_cfg(check_only: bool) -> bool:
    if not VIDEO_CFG.exists():
        print(f"INFO [VideoSettings.cfg]: not present yet at {VIDEO_CFG} (will be created on first launch)")
        return True

    cfg = json.loads(VIDEO_CFG.read_text(encoding="utf-8"))
    cur_mode = cfg.get("WINDOWMODE")
    if cur_mode == 1:
        print("OK [VideoSettings.cfg]: WINDOWMODE=1 (Borderless Windowed)")
        return True

    if check_only:
        print(f"DRIFT [VideoSettings.cfg]: WINDOWMODE={cur_mode}, target=1")
        return False

    LATEST_BACKUP.mkdir(parents=True, exist_ok=True)
    shutil.copy2(VIDEO_CFG, LATEST_BACKUP / "VideoSettings.cfg")

    cfg["WINDOWMODE"] = 1
    tmp = VIDEO_CFG.with_suffix(".cfg.tmp")
    tmp.write_text(json.dumps(cfg, indent="\t") + "\n", encoding="utf-8")
    tmp.replace(VIDEO_CFG)
    print(f"UPDATED [VideoSettings.cfg]: WINDOWMODE {cur_mode} -> 1 (Borderless)")
    return True


def restore_initial() -> None:
    for src_name, dst in [("user.reg", USER_REG), ("VideoSettings.cfg", VIDEO_CFG)]:
        src = INITIAL_BACKUP / src_name
        if src.exists():
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(src, dst)
            print(f"RESTORED: {src} -> {dst}")
        else:
            print(f"SKIP: backup {src} does not exist")


def main() -> int:
    parser = argparse.ArgumentParser(description="Per-app CrossOver configuration for NBA 2K22")
    parser.add_argument("--check", action="store_true", help="Audit only without modifying files")
    parser.add_argument("--restore", action="store_true", help="Restore initial user.reg & VideoSettings.cfg backups")
    args = parser.parse_args()

    if args.restore:
        restore_initial()
        return 0

    ok_reg = apply_user_reg(args.check)
    ok_vid = apply_video_cfg(args.check)
    return 0 if (ok_reg and ok_vid) else 1


if __name__ == "__main__":
    raise SystemExit(main())
