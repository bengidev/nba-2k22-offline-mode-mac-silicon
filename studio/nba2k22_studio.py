#!/usr/bin/env python3
"""macOS Web Control Panel (Zero-WPF) for NBA 2K22 Option 2 + Offline Cutscene Bridge."""

from __future__ import annotations

import argparse
import json
import math
import os
import re
import subprocess
import sys
import threading
import time
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any
from urllib.parse import parse_qs, urlparse

STUDIO_DIR = Path(__file__).resolve().parent
if str(STUDIO_DIR) not in sys.path:
    sys.path.insert(0, str(STUDIO_DIR))

import accessories_catalog as ac
import tattoo_presets as tp

WORKSPACE = Path(__file__).resolve().parent.parent
GAME_DIR = WORKSPACE / "NBA 2K22"
BRIDGE_DIR = GAME_DIR / "nba2k22_bridge"
CFG_PATH = BRIDGE_DIR / "bridge_config.json"
CMD_PATH = BRIDGE_DIR / "cmd.json"
STATE_PATH = BRIDGE_DIR / "state.json"
LOG_PATH = BRIDGE_DIR / "bridge.log"
SCENES_PATH = Path(__file__).resolve().parent / "scenes_catalog.json"
BACKUP_SCRIPT = WORKSPACE / "scripts" / "backup_saves.sh"
NLSC_DROP_DIR = WORKSPACE / "nlsc_drop"
TOOLS_DIR = WORKSPACE / "tools" / "NBA2K22_Tools"

BOTTLE_NAME = os.environ.get("CROSSOVER_BOTTLE", "Windows 10 Bottle")
BOTTLE_DIR = Path(
    os.environ.get(
        "CROSSOVER_BOTTLE_DIR",
        str(Path.home() / "Library/Application Support/CrossOver/Bottles" / BOTTLE_NAME),
    )
)
USER_REG_PATH = BOTTLE_DIR / "user.reg"
VIDEO_CFG_PATH = (
    BOTTLE_DIR
    / "drive_c/users/crossover/AppData/Roaming/2K Sports/NBA 2K22/VideoSettings.cfg"
)
WPF_DIR = BOTTLE_DIR / "drive_c/windows/Microsoft.NET/Framework64/v4.0.30319/WPF"

_CMD_LOCK = threading.Lock()
_LAST_SEQ = 0


DEFAULT_CFG: dict[str, Any] = {
    "cutscene_bridge": 1,
    "bypass_validate_clothes": 1,
    "freeze_sp": 0,
    "freeze_sp_val": 9999999,
    "freeze_vc": 0,
    "freeze_vc_val": 9999999,
    "auto_max_badges": 0,
    "offline_store_purchase": 1,
    "offline_practice_fix": 1,
    "max_all_include_ovr": 1,
    "offline_neighborhood_guard": 1,
    "auto_unlock_wardrobe": 1,
}


def read_json_safe(path: Path) -> dict[str, Any] | None:
    try:
        if not path.exists():
            return None
        return json.loads(path.read_text(encoding="utf-8", errors="ignore"))
    except Exception:
        return None


def write_json_atomic(path: Path, obj: dict[str, Any]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(path.suffix + ".tmp")
    tmp.write_text(json.dumps(obj, indent=2), encoding="utf-8")
    os.replace(tmp, path)


def write_text_atomic(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(path.suffix + ".tmp")
    tmp.write_text(text, encoding="utf-8")
    os.replace(tmp, path)


def run_save_backup() -> tuple[bool, str]:
    if not BACKUP_SCRIPT.exists():
        return False, "backup_saves.sh not found"
    try:
        proc = subprocess.run(
            ["/bin/bash", str(BACKUP_SCRIPT)],
            cwd=str(WORKSPACE),
            capture_output=True,
            text=True,
            timeout=30,
        )
        out = (proc.stdout or proc.stderr or "").strip()
        return proc.returncode == 0, out
    except Exception as exc:
        return False, str(exc)


def parse_offline_tattoos_file(path: Path) -> tuple[str, str, list[dict[str, Any]]]:
    if not path.exists():
        return "", "", []
    preset = ""
    scope = ""
    default_style = 0
    explicit_default_style = False
    slots: list[dict[str, Any]] = []
    for raw_line in path.read_text(encoding="utf-8", errors="ignore").splitlines():
        line = raw_line.strip()
        if not line:
            continue
        if line.startswith("#"):
            body = line[1:].strip()
            if body.startswith("preset="):
                preset = body[7:].strip()
                ptok = preset.lower()
                if not explicit_default_style and (
                    "greyscale" in ptok or "grayscale" in ptok or "blackwork" in ptok
                ):
                    default_style = 2
            elif body.startswith("scope="):
                scope = body[6:].strip()
            elif body.startswith("color_style="):
                try:
                    default_style = tp.resolve_tattoo_color_style(body[12:].strip(), default=0)
                    explicit_default_style = True
                except ValueError:
                    pass
            continue
        parts = line.split()
        if len(parts) < 6:
            continue
        try:
            zid = int(parts[0])
            tid = int(parts[1])
            x = float(parts[2])
            y = float(parts[3])
            sx = float(parts[4])
            sy = float(parts[5])
            rot = float(parts[6]) if len(parts) >= 7 else 0.0
        except ValueError:
            continue
        if len(parts) >= 8:
            try:
                st = tp.resolve_tattoo_color_style(parts[7], default=default_style)
            except ValueError:
                st = default_style
        else:
            st = default_style
        if zid not in tp.ZONE_NAMES or not (1 <= tid <= tp.TATTOO_MAX_ID):
            continue
        slots.append({
            "slot": len(slots),
            "zone": zid,
            "id": tid,
            "style": st,
            "x": x,
            "y": y,
            "sx": sx,
            "sy": sy,
            "rot": rot % 360.0,
        })
        if len(slots) >= tp.MAX_TATTOO_SLOTS:
            break
    return preset, scope, slots


def enrich_tattoo_slot_row(raw: dict[str, Any], idx: int | None = None) -> dict[str, Any]:
    zid = tp.resolve_tattoo_zone(raw.get("zone", 0))
    tid = int(raw.get("id", raw.get("tattoo_id", 0)))
    try:
        st = tp.resolve_tattoo_color_style(raw.get("style", 0), default=0)
    except ValueError:
        st = 0
    sx = float(raw.get("sx", raw.get("scale", 0.25)))
    sy = float(raw.get("sy", sx))
    rot = float(raw.get("rot", raw.get("rotation", 0.0)))
    art = tp.NBA2K22_ART_CATALOG.get(tid)
    return {
        "slot": int(raw.get("slot", idx if idx is not None else 0)),
        "zone": zid,
        "zone_name": tp.ZONE_NAMES.get(zid, f"zone_{zid}"),
        "id": tid,
        "style": st,
        "style_label": tp.TATTOO_COLOR_STYLES[st][1],
        "name": art[0] if art else f"tattoo_{tid}",
        "label": art[1] if art else f"Tattoo #{tid}",
        "x": round(float(raw.get("x", 0.0)), 4),
        "y": round(float(raw.get("y", 0.0)), 4),
        "sx": round(sx, 4),
        "sy": round(sy, 4),
        "rot": round(rot, 2),
    }


def write_offline_tattoos_and_slots(
    bridge_dir: Path,
    slots: list[dict[str, Any]],
    preset: str,
    scope: str,
) -> None:
    persist_path = bridge_dir / "offline_tattoos.txt"
    slots_path = bridge_dir / "tattoos_slots.json"
    norm_entries = [
        {
            "zone": tp.resolve_tattoo_zone(s["zone"]),
            "tattoo_id": int(s.get("id", s.get("tattoo_id"))),
            "style": tp.resolve_tattoo_color_style(s.get("style", 0), default=0),
            "x": float(s["x"]),
            "y": float(s["y"]),
            "sx": float(s.get("sx", s.get("scale", 0.25))),
            "sy": float(s.get("sy", s.get("scale", 0.25))),
            "rot": float(s.get("rot", s.get("rotation", 0.0))),
        }
        for s in slots[: tp.MAX_TATTOO_SLOTS]
    ]
    write_text_atomic(
        persist_path,
        tp.format_tattoo_pack_file(norm_entries, preset, scope=scope, replace=True),
    )
    enriched = [enrich_tattoo_slot_row(s, idx=i) for i, s in enumerate(norm_entries)]
    write_json_atomic(
        slots_path,
        {
            "ok": True,
            "count": len(enriched),
            "max_slots": tp.MAX_TATTOO_SLOTS,
            "active_preset": preset,
            "active_scope": scope,
            "rts_ready": False,
            "slots": enriched,
        },
    )


def write_offline_accessories_and_state(
    bridge_dir: Path,
    values: dict[str, int],
    preset: str,
    auto_apply: bool,
) -> None:
    clean = ac.validate_accessory_values(values)
    persist_path = bridge_dir / "offline_accessories.txt"
    state_path = bridge_dir / "accessories_state.json"
    write_text_atomic(
        persist_path,
        ac.format_accessories_file(clean, preset=preset, auto_apply=auto_apply),
    )
    write_json_atomic(
        state_path,
        {
            "ok": True,
            "live_valid": False,
            "pd_count": 0,
            "auto_apply": bool(auto_apply),
            "active_preset": preset,
            "values": clean,
        },
    )


def load_or_init_cfg() -> dict[str, Any]:
    cfg = dict(DEFAULT_CFG)
    cur = read_json_safe(CFG_PATH)
    if isinstance(cur, dict):
        for k, v in cur.items():
            if k in cfg:
                cfg[k] = v
    return cfg


def init_seq_counter() -> int:
    global _LAST_SEQ
    if _LAST_SEQ > 0:
        return _LAST_SEQ
    best = 0
    cmd = read_json_safe(CMD_PATH)
    if isinstance(cmd, dict):
        try:
            best = max(best, int(cmd.get("seq", 0)))
        except Exception:
            pass
    st = read_json_safe(STATE_PATH)
    if isinstance(st, dict):
        try:
            best = max(best, int(st.get("last_cmd_seq", 0)))
        except Exception:
            pass
    _LAST_SEQ = best
    return _LAST_SEQ


def next_cmd_seq() -> int:
    global _LAST_SEQ
    init_seq_counter()
    _LAST_SEQ += 1
    return _LAST_SEQ


def inspect_user_reg() -> dict[str, Any]:
    res = {
        "exists": USER_REG_PATH.exists(),
        "appdefault_section": False,
        "dinput8": None,
        "d3d11": None,
    }
    if not USER_REG_PATH.exists():
        return res
    try:
        text = USER_REG_PATH.read_text(encoding="utf-8", errors="ignore")
        pattern = re.compile(
            r"^\[Software\\\\Wine\\\\AppDefaults\\\\NBA2K22\.exe\\\\DllOverrides\][^\n]*\n(.*?)(?=^\[|\Z)",
            re.MULTILINE | re.DOTALL,
        )
        m = pattern.search(text)
        if m:
            res["appdefault_section"] = True
            body = m.group(1)
            for key in ("dinput8", "d3d11"):
                km = re.search(rf'^"{key}"="([^"]*)"', body, re.MULTILINE)
                if km:
                    res[key] = km.group(1)
    except Exception as exc:
        res["error"] = str(exc)
    return res


def inspect_environment_status() -> dict[str, Any]:
    video = read_json_safe(VIDEO_CFG_PATH) or {}
    drop_items = []
    if NLSC_DROP_DIR.exists():
        drop_items = sorted(
            p.name + ("/" if p.is_dir() else "")
            for p in NLSC_DROP_DIR.iterdir()
            if not p.name.startswith(".") and p.name.lower() != "__macosx"
        )
    plugins_dir = GAME_DIR / "NBA2K_Hook" / "Plugins"
    scripts_dir = GAME_DIR / "NBA2K_Hook" / "Scripts"
    mods_dir = GAME_DIR / "mods"
    plugin_files = sorted(p.name + ("/" if p.is_dir() else "") for p in plugins_dir.iterdir() if not p.name.startswith(".")) if plugins_dir.exists() else []
    script_files = sorted(p.name + ("/" if p.is_dir() else "") for p in scripts_dir.iterdir() if not p.name.startswith(".")) if scripts_dir.exists() else []
    mod_packs = sorted(p.name for p in mods_dir.iterdir() if p.is_dir() and not p.name.startswith(".")) if mods_dir.exists() else []
    tools_exe = TOOLS_DIR / "NBA2K22 Tools.exe"
    if not tools_exe.exists():
        tools_exe = TOOLS_DIR / "NBA2K22_Tools.exe"
    if not tools_exe.exists() and TOOLS_DIR.exists():
        found = list(TOOLS_DIR.glob("*.exe"))
        if found:
            tools_exe = found[0]
    return {
        "companion_dinput8": (GAME_DIR / "dinput8.dll").exists(),
        "hook_d3d11": (GAME_DIR / "d3d11.dll").exists(),
        "hook_chained_dinput8": (GAME_DIR / "looyh_dinput8.dll").exists(),
        "nba2k_hook_dll": (GAME_DIR / "NBA2K_Hook.dll").exists(),
        "hook_folder": (GAME_DIR / "NBA2K_Hook").is_dir(),
        "mods_folder": mods_dir.is_dir(),
        "mod_packs": mod_packs,
        "plugin_files": plugin_files,
        "script_files": script_files,
        "tools_exe_exists": tools_exe.exists(),
        "tools_exe_name": tools_exe.name if tools_exe.exists() else None,
        "wpf_installed": WPF_DIR.is_dir(),
        "windowmode": video.get("WINDOWMODE"),
        "user_reg": inspect_user_reg(),
        "drop_files": drop_items,
    }


def collect_state() -> dict[str, Any]:
    state = read_json_safe(STATE_PATH)
    cfg = load_or_init_cfg()
    alive = False
    age_sec = None
    if STATE_PATH.exists():
        age_sec = round(max(0.0, time.time() - STATE_PATH.stat().st_mtime), 2)
        alive = age_sec < 4.5
    return {
        "bridge_alive": alive,
        "state_age_sec": age_sec,
        "state": state,
        "config": state.get("config", cfg) if isinstance(state, dict) else cfg,
        "env": inspect_environment_status(),
    }


def apply_offline_cfg_if_needed(payload: dict[str, Any], bridge_alive: bool) -> None:
    if bridge_alive:
        return
    action = payload.get("action")
    cfg = load_or_init_cfg()
    changed = False
    if action == "set_config":
        for k in DEFAULT_CFG:
            if k in payload:
                cfg[k] = int(payload[k])
                changed = True
    elif action == "max_all":
        cfg["cutscene_bridge"] = 1
        cfg["bypass_validate_clothes"] = 1
        cfg["offline_store_purchase"] = 1
        cfg["offline_practice_fix"] = 1
        cfg["freeze_sp_val"] = 9999999
        cfg["freeze_vc_val"] = 9999999
        if "include_ovr" in payload:
            cfg["max_all_include_ovr"] = 1 if int(payload["include_ovr"]) else 0
        changed = True
    elif action == "set_sp" and "amount" in payload:
        cfg["freeze_sp_val"] = int(payload["amount"])
        changed = True
    elif action == "set_vc" and "vc" in payload:
        cfg["freeze_vc_val"] = int(payload["vc"])
        changed = True
    if changed:
        write_json_atomic(CFG_PATH, cfg)


def read_log_tail(max_lines: int = 80) -> str:
    if not LOG_PATH.exists():
        return "(bridge.log not found yet — launch NBA2K22.exe first)"
    try:
        lines = LOG_PATH.read_text(encoding="utf-8", errors="ignore").splitlines()
        return "\n".join(lines[-max_lines:])
    except Exception as exc:
        return f"Failed to read log: {exc}"


HTML_PAGE = r"""<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <meta name="viewport" content="width=device-width,initial-scale=1" />
  <title>NBA 2K22 Studio — Offline MyCAREER, Cutscenes & Option 2 (macOS)</title>
  <style>
    :root {
      --bg: #0c1017;
      --panel: #141b26;
      --panel2: #1b2433;
      --border: #293548;
      --text: #e6edf3;
      --muted: #8b9bb4;
      --accent: #f97316;
      --accent2: #38bdf8;
      --ok: #22c55e;
      --warn: #eab308;
      --err: #ef4444;
    }
    * { box-sizing: border-box; }
    body {
      margin: 0; font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif;
      background: var(--bg); color: var(--text); line-height: 1.45;
    }
    header {
      padding: 16px 24px; background: linear-gradient(135deg, #161d29, #0f1622);
      border-bottom: 1px solid var(--border); display: flex; flex-wrap: wrap;
      align-items: center; justify-content: space-between; gap: 12px;
    }
    .brand h1 { margin: 0; font-size: 18px; letter-spacing: 0.3px; }
    .brand p { margin: 2px 0 0; font-size: 12px; color: var(--muted); }
    .status-row { display: flex; gap: 8px; flex-wrap: wrap; align-items: center; }
    .pill {
      padding: 5px 10px; border-radius: 999px; font-size: 12px; font-weight: 600;
      background: var(--panel2); border: 1px solid var(--border);
    }
    .pill.ok { border-color: rgba(34,197,94,0.45); color: #86efac; background: rgba(34,197,94,0.12); }
    .pill.off { border-color: rgba(239,68,68,0.45); color: #fca5a5; background: rgba(239,68,68,0.12); }
    .pill.info { border-color: rgba(56,189,248,0.4); color: #7dd3fc; }
    nav.tabs {
      display: flex; gap: 6px; padding: 10px 24px; background: var(--panel);
      border-bottom: 1px solid var(--border); flex-wrap: wrap;
    }
    nav.tabs button {
      background: transparent; color: var(--muted); border: 1px solid transparent;
      padding: 8px 14px; border-radius: 8px; cursor: pointer; font-weight: 600; font-size: 13px;
    }
    nav.tabs button.active {
      background: var(--panel2); color: var(--text); border-color: var(--border);
      box-shadow: inset 0 -2px 0 var(--accent);
    }
    main { max-width: 1180px; margin: 0 auto; padding: 20px 24px 48px; }
    .tab-pane { display: none; }
    .tab-pane.active { display: block; }
    .grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(290px, 1fr)); gap: 16px; }
    .card {
      background: var(--panel); border: 1px solid var(--border); border-radius: 12px; padding: 16px;
      margin-bottom: 16px;
    }
    .card h2 { margin: 0 0 10px; font-size: 15px; color: #f8fafc; }
    .card p.hint { margin: 0 0 12px; font-size: 12.5px; color: var(--muted); }
    .stat-box {
      background: var(--panel2); border: 1px solid var(--border); border-radius: 8px; padding: 10px 12px;
    }
    .stat-label { font-size: 11px; color: var(--muted); text-transform: uppercase; letter-spacing: 0.4px; }
    .stat-val { font-size: 20px; font-weight: 700; margin-top: 2px; font-variant-numeric: tabular-nums; }
    .row { display: flex; gap: 10px; flex-wrap: wrap; align-items: center; margin-bottom: 10px; }
    label.field { display: flex; flex-direction: column; gap: 4px; font-size: 12px; color: var(--muted); flex: 1; min-width: 130px; }
    input[type="number"], input[type="text"], select {
      background: var(--bg); color: var(--text); border: 1px solid var(--border);
      border-radius: 7px; padding: 8px 10px; font-size: 13px; width: 100%;
    }
    button.btn {
      background: var(--panel2); color: var(--text); border: 1px solid var(--border);
      padding: 8px 14px; border-radius: 8px; cursor: pointer; font-weight: 600; font-size: 13px;
    }
    button.btn:hover { border-color: var(--accent2); }
    button.btn.primary { background: var(--accent); border-color: var(--accent); color: #090d14; }
    button.btn.secondary { background: rgba(56,189,248,0.16); border-color: var(--accent2); color: #bae6fd; }
    button.btn.good { background: rgba(34,197,94,0.16); border-color: var(--ok); color: #bbf7d0; }
    button.btn.danger { background: rgba(239,68,68,0.16); border-color: var(--err); color: #fecaca; }
    button.btn.sm { padding: 5px 10px; font-size: 12px; }
    .pill.warn { border-color: rgba(234,179,8,0.45); color: #fde68a; background: rgba(234,179,8,0.12); }
    .pills { display: flex; gap: 6px; flex-wrap: wrap; margin-bottom: 12px; }
    .pill-btn {
      background: var(--panel2); color: var(--muted); border: 1px solid var(--border);
      padding: 5px 12px; border-radius: 999px; cursor: pointer; font-size: 12px; font-weight: 600;
    }
    .pill-btn.active { background: rgba(249,115,22,0.18); border-color: var(--accent); color: #fed7aa; }
    .preset-grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(310px, 1fr)); gap: 14px; }
    .preset-card {
      background: var(--panel2); border: 1px solid var(--border); border-radius: 10px; padding: 14px;
      display: flex; flex-direction: column; gap: 8px;
    }
    .preset-title-row { display: flex; justify-content: space-between; align-items: flex-start; gap: 8px; }
    .preset-title-row h3 { margin: 0; font-size: 14.5px; color: #f8fafc; }
    .preset-style-tag {
      font-size: 11px; text-transform: uppercase; padding: 2px 8px; border-radius: 999px;
      background: rgba(56,189,248,0.12); border: 1px solid rgba(56,189,248,0.35); color: #7dd3fc;
      white-space: nowrap;
    }
    .preset-highlights { margin: 0; padding-left: 16px; color: var(--muted); font-size: 11.5px; line-height: 1.45; }
    .scope-row { display: grid; grid-template-columns: 1fr 1fr; gap: 6px; margin-top: auto; padding-top: 6px; }
    .tat-table-wrap { max-height: 360px; overflow: auto; border: 1px solid var(--border); border-radius: 8px; background: #0a0f16; }
    table.tat-table { width: 100%; border-collapse: collapse; font-size: 12px; }
    table.tat-table th, table.tat-table td {
      padding: 7px 9px; border-bottom: 1px solid #1a2332; text-align: left; white-space: nowrap;
    }
    table.tat-table th { position: sticky; top: 0; background: #101722; color: var(--muted); font-weight: 600; }
    .toggle { display: flex; align-items: center; gap: 8px; font-size: 13px; cursor: pointer; user-select: none; }
    .toggle input { width: 16px; height: 16px; accent-color: var(--accent); }
    pre.logbox {
      background: #070a0f; border: 1px solid var(--border); border-radius: 8px; padding: 12px;
      font-size: 11.5px; color: #cbd5e1; max-height: 260px; overflow: auto; white-space: pre-wrap;
    }
    .scene-list {
      max-height: 330px; overflow: auto; border: 1px solid var(--border); border-radius: 8px; background: #0a0f16;
    }
    .scene-item {
      display: flex; justify-content: space-between; align-items: center; gap: 8px;
      padding: 8px 10px; border-bottom: 1px solid #1a2332; font-size: 12.5px;
    }
    .scene-item:hover { background: #141e2c; }
    .scene-meta { color: var(--muted); font-size: 11px; }
    .toast {
      position: fixed; right: 20px; bottom: 20px; background: #162231; border: 1px solid var(--accent2);
      padding: 10px 14px; border-radius: 10px; font-size: 13px; max-width: 420px; display: none;
      box-shadow: 0 10px 30px rgba(0,0,0,0.45);
    }
    .banner {
      padding: 10px 12px; border-radius: 8px; font-size: 12.5px; margin-bottom: 12px;
      background: rgba(234,179,8,0.1); border: 1px solid rgba(234,179,8,0.35); color: #fde68a;
    }
    .checklist { list-style: none; padding: 0; margin: 0; }
    .checklist li {
      padding: 7px 0; border-bottom: 1px solid #1c2636; display: flex; justify-content: space-between; gap: 10px; font-size: 13px;
    }
    code { background: #090e15; padding: 2px 6px; border-radius: 4px; font-size: 12px; color: #7dd3fc; }
    .acc-paired-row {
      display: grid; grid-template-columns: 1.35fr 1fr 1fr 0.9fr; gap: 8px;
      align-items: end; padding: 8px 10px; margin-bottom: 8px;
      background: var(--panel2); border: 1px solid var(--border); border-radius: 8px;
    }
    .acc-misc-grid {
      display: grid; grid-template-columns: repeat(auto-fit, minmax(175px, 1fr)); gap: 10px;
      margin-top: 8px;
    }
    @media (max-width: 780px) {
      .acc-paired-row { grid-template-columns: 1fr 1fr; }
    }
  </style>
</head>
<body>
<header>
  <div class="brand">
    <h1>NBA 2K22 Studio — Offline MyCAREER, Cutscene Bridge & Option 2</h1>
    <p>macOS Control Panel (Zero-WPF) for CrossOver Preview 27.0 • Atomic IPC to <code>dinput8.dll</code></p>
  </div>
  <div class="status-row">
    <span id="pillBridge" class="pill off">Bridge: Offline</span>
    <span id="pillMode" class="pill info">Mode: -</span>
    <span id="pillHook" class="pill info">Cutscene Hook: -</span>
    <span id="pillCartHook" class="pill info">Store Cart Hook: -</span>
    <span id="pillTattooHook" class="pill info">Tattoo Hook: -</span>
  </div>
</header>

<nav class="tabs">
  <button class="active" data-tab="tabDash">1. Dashboard & Quick Max</button>
  <button data-tab="tabCurrency">2. Currency, Attributes & Badges</button>
  <button data-tab="tabCutscenes">3. Cutscene Studio (Offline)</button>
  <button data-tab="tabAccessories">4. Accessories & Gear</button>
  <button data-tab="tabCosmetics">5. Cosmetics & Tattoos</button>
  <button data-tab="tabMods">6. Mod Manager & NLSC Setup</button>
</nav>

<main>
  <!-- TAB 1 -->
  <section id="tabDash" class="tab-pane active">
    <div class="grid">
      <div class="card">
        <h2>Live Game Status</h2>
        <div class="grid" style="grid-template-columns:1fr 1fr;gap:10px;">
          <div class="stat-box"><div class="stat-label">Offline SP (Attributes)</div><div id="statSP" class="stat-val">-</div></div>
          <div class="stat-box"><div class="stat-label">Global VC</div><div id="statVC" class="stat-val">-</div></div>
          <div class="stat-box"><div class="stat-label">Badge Points (F/S/P/D)</div><div id="statBadges" class="stat-val" style="font-size:15px;">-</div></div>
          <div class="stat-box"><div class="stat-label">Cutscene Hits</div><div id="statHits" class="stat-val">-</div></div>
          <div class="stat-box" style="grid-column: 1 / -1;"><div class="stat-label">MyPLAYER OVR &amp; Upgrades</div><div id="statOVR" class="stat-val" style="font-size:17px;">-</div></div>
        </div>
        <p id="nbhGuardDashStatus" class="hint" style="margin-top:8px;">Neighborhood Guard: -</p>
        <p id="lastStatusText" class="hint" style="margin-top:6px;">Last status: -</p>
      </div>

      <div class="card">
        <h2>Quick Actions & Save Safety</h2>
        <p class="hint">Maximize attribute SP, VC, MT, Tokens, Badge Upgrade Points (while a MyCAREER save is loaded), optionally set MyPLAYER OVR to 99, and enable the Cutscene Bridge plus ValidateClothes bypass in 1 click.</p>
        <label class="toggle" style="margin-bottom:6px;">
          <input id="chkMaxAllOvr" type="checkbox" checked onchange="saveConfig()" />
          <strong>Include 99 OVR (Max Attributes to Build Cap)</strong>
        </label>
        <label class="toggle" style="margin-bottom:10px; color:var(--muted); font-size:12px;">
          <input id="chkMaxAllUnlockCaps" type="checkbox" />
          Also unlock all 19 attribute caps to 100% (Demigod Build)
        </label>
        <div class="row">
          <button class="btn primary" onclick="runMaxAll()">Max All</button>
          <button class="btn good" onclick="backupSaves()">Backup Saves Now</button>
        </div>
        <div class="banner" style="margin-top:8px;">
          <strong>MyCAREER Offline Tips:</strong> <em>SP / VC / Cutscene Toggle</em> can be adjusted anytime. <em>Badge Upgrade Points</em>, <em>IsPreludeOver</em>, and <em>StoryScene Trigger</em> become writable once a MyCAREER save is loaded.
        </div>
      </div>
    </div>

    <div class="card">
      <div class="row" style="justify-content:space-between;">
        <h2 style="margin:0;">Companion DLL Runtime Log (<code>bridge.log</code>)</h2>
        <button class="btn" onclick="refreshLog()">Refresh Log</button>
      </div>
      <pre id="logBox" class="logbox">Loading log...</pre>
    </div>
  </section>

  <!-- TAB 2 -->
  <section id="tabCurrency" class="tab-pane">
    <div class="grid">
      <div class="card">
        <h2>Offline MyCAREER SP (Attribute Upgrades)</h2>
        <p class="hint">Modifies local SP balance at <code>CareerMode_GetCurrency (0x14632b478 + 0x469b58)</code> to purchase MyPLAYER attribute upgrades in MyCAREER Offline.</p>
        <div class="row">
          <label class="field">SP Amount <input id="inSP" type="number" min="0" max="99999999" value="9999999" /></label>
        </div>
        <div class="row">
          <button class="btn primary" onclick="sendCmd({action:'set_sp', amount:+val('inSP')})">Set Offline SP</button>
          <button class="btn secondary" onclick="setVal('inSP',9999999); sendCmd({action:'set_sp', amount:9999999})">Max 9,999,999</button>
        </div>
        <label class="toggle"><input id="chkFreezeSP" type="checkbox" onchange="saveConfig()" /> Auto Lock / Freeze SP</label>
      </div>

      <div class="card">
        <h2>Global Currency (VC / MT / Tokens)</h2>
        <p class="hint">Writes directly to the global array <code>0x14648db08</code> (<code>VC</code>, <code>MyTEAM MT</code>, <code>Tokens</code>).</p>
        <div class="row">
          <label class="field">VC <input id="inVC" type="number" min="0" value="9999999" /></label>
          <label class="field">MT <input id="inMT" type="number" min="0" value="9999999" /></label>
          <label class="field">Tokens <input id="inTokens" type="number" min="0" value="9999" /></label>
        </div>
        <div class="row">
          <button class="btn primary" onclick="sendCmd({action:'set_vc', vc:+val('inVC'), mt:+val('inMT'), tokens:+val('inTokens')})">Apply VC / MT / Tokens</button>
        </div>
        <label class="toggle"><input id="chkFreezeVC" type="checkbox" onchange="saveConfig()" /> Auto Lock / Freeze VC</label>
        <label class="toggle" style="margin-top:6px;"><input id="chkOfflineStore" type="checkbox" onchange="saveConfig()" /> Enable Offline VC Store &amp; Cart Purchase Bypass</label>
        <p id="storeLiveInfo" class="hint" style="margin-top:6px;">Offline Store status: waiting for game...</p>
      </div>
    </div>

    <div class="card">
      <h2>MyPLAYER Attributes &amp; 99 OVR (Offline Progression Bypass)</h2>
      <p class="hint">Manual upgrades in <em>Progression &rarr; Attributes</em> stall with <em>"Calculating upgrade cost. Please try again in a few moments."</em> when playing an online MyCAREER save offline (Mode 3 waits for 2K server VC pricing). Use the native actions below while a MyCAREER save is loaded to set all 19 upgradable attributes, <code>EndGameProgressPoints</code>, and synced <code>PLAYERDATA</code> ratings directly to <strong>99 OVR</strong>.</p>
      <div class="row">
        <button class="btn primary" onclick="sendCmd({action:'set_ovr_99', unlock_all_caps:0})">Set 99 OVR (Build Cap)</button>
        <button class="btn secondary" onclick="sendCmd({action:'set_ovr_99', unlock_all_caps:1})">Set 99 OVR + Unlock All Caps</button>
      </div>
      <p id="ovrLiveInfo" class="hint" style="margin-top:8px;">Live OVR status: load a MyCAREER save to inspect or upgrade to 99 OVR.</p>
    </div>

    <div class="card">
      <h2>Badge Upgrade Points (MyCAREER)</h2>
      <p class="hint">Updates category indices <code>1..4</code> (<code>Finishing, Shooting, Playmaking, Defense/Rebounding</code>) in <code>earned_badge_pts</code> (+0x17a64) &amp; <code>extra_badge_pts</code> (+0x17a9c) while syncing the 8-bit <code>USERDATA_MYPLAYER+0x2822c</code> pool (<code>earned &gt;= extra</code> &amp; <code>sum(extra) &lt;= 255</code>). <strong>Auto-Fit Max All Badges</strong> calculates your build's exact spendable points across all 20 badges per category so <code>Earned == Potential</code> with zero unspendable leftover. Requires an active MyCAREER save.</p>
      <div class="row">
        <label class="field">Finishing <input id="inB0" type="number" min="0" max="200" value="80" /></label>
        <label class="field">Shooting <input id="inB1" type="number" min="0" max="200" value="60" /></label>
        <label class="field">Playmaking <input id="inB2" type="number" min="0" max="200" value="60" /></label>
        <label class="field">Defense/Reb <input id="inB3" type="number" min="0" max="200" value="60" /></label>
        <label class="field">Extra / Cat (0..63) <input id="inBExtra" type="number" min="0" max="63" value="59" /></label>
      </div>
      <div class="row">
        <button class="btn primary" onclick="autoMaxBadges()">Auto-Fit Max All Badges (Full Fill)</button>
        <button class="btn secondary" onclick="applyBadges()">Apply Custom Points</button>
        <label class="toggle"><input id="chkAutoBadges" type="checkbox" onchange="saveConfig()" /> Keep at Auto-Max during MyCAREER session</label>
      </div>
      <p id="badgeLiveInfo" class="hint">Live badge status: waiting for MyCAREER save...</p>
    </div>
  </section>

  <!-- TAB 3 -->
  <section id="tabCutscenes" class="tab-pane">
    <div class="grid">
      <div class="card">
        <h2>Cutscene Bridge (MyCAREER Offline Mode 4 → 3)</h2>
        <p class="hint">Returns mode <code>3</code> exclusively to callers inside <code>dir_story.vcc</code>, <code>StorySceneEnvironment</code>, <code>Director2</code>, and <code>CareerTimeline</code> while keeping the rest of the game and local saves in mode <code>4</code>.</p>
        <label class="toggle" style="margin-bottom:12px;">
          <input id="chkCutsceneBridge" type="checkbox" onchange="saveConfig()" />
          <strong>Enable Offline Cutscene Bridge</strong>
        </label>
        <div class="grid" style="grid-template-columns:1fr 1fr;gap:8px;">
          <div class="stat-box"><div class="stat-label">dir_story.vcc</div><div id="hitDirStory" class="stat-val">0</div></div>
          <div class="stat-box"><div class="stat-label">StorySceneEnv</div><div id="hitStoryEnv" class="stat-val">0</div></div>
          <div class="stat-box"><div class="stat-label">Director2</div><div id="hitDirector2" class="stat-val">0</div></div>
          <div class="stat-box"><div class="stat-label">CareerTimeline</div><div id="hitTimeline" class="stat-val">0</div></div>
        </div>
        <p id="lastCutsceneRa" class="hint" style="margin-top:8px;">Last intercepted RA: -</p>
      </div>

      <div class="card">
        <h2>StoryData &amp; Prelude Flag Controls</h2>
        <p class="hint"><code>IsPreludeOver</code> (<code>StoryData + 0xc3</code>) controls whether the story/prelude progression remains active. Queued local scene slots can also be monitored here.</p>
        <div class="row">
          <button class="btn secondary" onclick="sendCmd({action:'set_prelude_over', value:0})">Set IsPreludeOver = 0 (Enable Story)</button>
          <button class="btn" onclick="sendCmd({action:'set_prelude_over', value:1})">Set IsPreludeOver = 1 (Finished)</button>
        </div>
        <div id="storyStateInfo" class="stat-box" style="font-size:12.5px;">StoryData: not active</div>
        <div class="banner" style="margin-top:10px;">
          <strong>Honest Scope:</strong> Pre-Game, SuperTunnel, On-Court Story, Press Conferences, Milestone/Endorsement scenes, and local <code>Director2</code> scenes trigger automatically offline. Online NPC questlines in <em>Cancha Del Mar</em> that query 2K servers do not fire organically, though all 3,707 scene assets are browsable and manually triggerable below.
        </div>
      </div>
    </div>

    <div class="card">
      <h2>Trigger &amp; Browse 3,707 StoryScenes</h2>
      <div class="row">
        <label class="field" style="max-width:150px;">Scene ID (1..3707) <input id="inSceneId" type="number" min="1" max="3707" value="238" /></label>
        <label class="field" style="max-width:190px;">Target Slot
          <select id="inSceneSlot">
            <option value="story">Queued Story (+0x5dac)</option>
            <option value="oncourt">On-Court (+0x5da4)</option>
            <option value="pregame">Pre-Game Entry (+0x5da8)</option>
          </select>
        </label>
        <div style="align-self:flex-end;">
          <button class="btn primary" onclick="triggerScene(+val('inSceneId'))">Queue Scene ID</button>
        </div>
      </div>
      <div class="row">
        <label class="field">Search Scene Name <input id="sceneSearch" type="text" placeholder="Type e.g.: DRAFT, FINAL, PRC, AGENT, TUNNEL..." oninput="renderScenes()" /></label>
        <label class="field" style="max-width:220px;">Filter Category
          <select id="sceneCat" onchange="renderScenes()">
            <option value="">All Categories</option>
          </select>
        </label>
      </div>
      <div id="sceneList" class="scene-list">Loading scene catalog...</div>
    </div>
  </section>

  <!-- TAB 4: ACCESSORIES & GEAR -->
  <section id="tabAccessories" class="tab-pane">
    <div class="card">
      <div class="row" style="justify-content:space-between; align-items:flex-start;">
        <div>
          <h2 style="margin-bottom:4px;">Native MyPLAYER Appearance Wardrobe (Live in Appearance &amp; In-Game)</h2>
          <p class="hint" style="margin-bottom:0;">Unlocks wearable <code>ONLINE_STORE_ITEM</code> ownership flags safely in-place (zero memory-pool bloat). Clicking <strong>Equip</strong> grants &amp; persists the item into <code>offline_inventory.txt</code>, equips directly into <code>USERDATA_MYPLAYER.EquipData</code> (<code>Home</code>, <code>Away</code>, <code>Pro-Am</code>, <code>Street</code>), and syncs with <code>CAREERMODE_DATA</code>.</p>
        </div>
        <label class="toggle" style="font-size:12px; color:var(--muted);">
          <input id="chkWardrobeAutoUnlock" type="checkbox" checked onchange="syncAutoUnlockWardrobe(this.checked)" />
          Auto-Unlock Wardrobe on Load
        </label>
      </div>
      <div id="wardrobeStatusBanner" class="banner" style="margin-top:10px;">
        Native Wardrobe status: waiting for game...
      </div>
      <div class="row">
        <button class="btn primary" title="Flips wearable store item ownership bits safely in-place (no memory-pool bloat) and exports the searchable catalog" onclick="unlockWardrobeNow()">Unlock All Accessories, Shoes &amp; Clothes Now</button>
        <button class="btn secondary" title="Reads live equipped closets and shoes from USERDATA_MYPLAYER.EquipData" onclick="refreshWardrobeState(true)">Refresh Live Equipped</button>
      </div>
      <p class="hint" style="margin-bottom:0;">Equip directly below (persists in <code>offline_inventory.txt</code> and syncs to <code>CAREERMODE_DATA</code>), or browse owned items inside <strong>MyPLAYER Appearance</strong> in-game.</p>
    </div>

    <div class="card">
      <h2>Currently Equipped Closets (<code>USERDATA_MYPLAYER.EquipData</code>)</h2>
      <div id="wardrobeShoesRow" class="stat-box" style="margin-bottom:10px; font-size:12.5px;">
        Shoes: Home=<code>-</code> | Away=<code>-</code> | Street=<code>-</code>
      </div>
      <div id="wardrobeEquippedContainer" class="preset-grid">
        <div class="stat-box">Load a MyCAREER save to view or edit equipped closets.</div>
      </div>
    </div>

    <div class="card">
      <h2>Searchable Native Wardrobe Catalog</h2>
      <div class="row">
        <label class="field">Search Catalog
          <input id="wardrobeSearch" type="text" placeholder="headband, sleeve, wrist, sock, nike, jordan, hoodie..." oninput="onWardrobeFilterChange()" />
        </label>
        <label class="field" style="max-width:220px;">Category / Slot
          <select id="wardrobeSlotFilter" onchange="onWardrobeFilterChange()">
            <option value="all">All Wearable Items</option>
            <option value="shoes">Shoes (NBA / Street)</option>
          </select>
        </label>
        <label class="field" style="max-width:220px;">Target Closet
          <select id="wardrobeTargetCloset">
            <option value="-1" selected>NBA Home + Away (0 &amp; 1)</option>
            <option value="0">NBA Home (0)</option>
            <option value="1">NBA Away (1)</option>
            <option value="4">Neighborhood / Street (4)</option>
            <option value="2">Pro-Am Home (2)</option>
            <option value="3">Pro-Am Away (3)</option>
          </select>
        </label>
      </div>
      <div class="row" style="justify-content:space-between;">
        <span id="wardrobeCatalogMeta" class="hint" style="margin:0;">Catalog not exported yet (launch game &amp; load MyCAREER, or click Unlock above).</span>
        <div class="row" style="margin:0;">
          <button class="btn sm" onclick="wardrobePrevPage()">Prev</button>
          <button class="btn sm" onclick="wardrobeNextPage()">Next</button>
        </div>
      </div>
      <div id="wardrobeCatalogList" class="scene-list" style="margin-top:8px;">
        <div class="scene-item"><span>Waiting for <code>wardrobe_catalog.json</code>...</span></div>
      </div>
    </div>

    <details style="margin-top:12px;">
      <summary style="cursor:pointer; font-weight:600; color:var(--muted); padding:10px 14px; background:var(--panel); border:1px solid var(--border); border-radius:10px;">Advanced Roster Bitfields (<code>PLAYERDATA</code>, 79 fields)</summary>
      <div class="card" style="margin-top:10px;">
        <div class="row" style="justify-content:space-between; align-items:flex-start;">
          <div>
            <h2 style="margin-bottom:4px;">On-Court Accessories, Socks &amp; Shoes Editor (Live <code>PLAYERDATA</code>)</h2>
            <p class="hint" style="margin-bottom:0;">Reads &amp; writes all 79 accessory, frequency, Home/Away color, sock, and shoe bitfields directly in roster <code>PLAYERDATA</code> &amp; persists to <code>offline_accessories.txt</code>. Backed by <strong>ValidateClothes Bypass</strong>.</p>
          </div>
          <label class="toggle" style="font-size:12px; color:var(--muted);">
            <input id="chkAccAutoApply" type="checkbox" checked />
            Auto-Reapply Saved Accessories on MyCAREER Load
          </label>
        </div>
        <div id="accStatusBanner" class="banner" style="margin-top:10px;">
          Accessories status: waiting for game...
        </div>
        <div class="row">
          <button class="btn primary" onclick="applyAccessories()">Apply Accessories to MyPLAYER</button>
          <button class="btn secondary" onclick="refreshAccessoriesLive()">Reload Live from Game</button>
          <button class="btn" onclick="mirrorLeftToRight()">Mirror Left &rarr; Right</button>
          <button class="btn good" onclick="setEquippedAlways()">Set Equipped Freq = Always</button>
          <button class="btn danger" onclick="clearAllAccessories()">Clear Body Accessories</button>
        </div>
      </div>

      <div class="card">
        <h2>Quick Pro Look Presets (1-Click Apply)</h2>
        <div id="accPresetsGrid" class="preset-grid">
          <div class="stat-box">Loading accessory presets...</div>
        </div>
      </div>

      <div id="accGroupsContainer">
        <div class="card"><p class="hint">Loading 79 accessory fields...</p></div>
      </div>
    </details>
  </section>

  <!-- TAB 5 -->
  <section id="tabCosmetics" class="tab-pane">
    <div class="card">
      <div class="row" style="justify-content:space-between; align-items:flex-start;">
        <div>
          <h2 style="margin-bottom:4px;">Tattoo Presets (<span id="tattooThemeTotal">14</span> Themes &times; 4 Body Scopes)</h2>
          <p class="hint" style="margin-bottom:0;">Pre-calibrated dense bodysuit layouts using manifest-verified NBA 2K22 artwork IDs. Auto-backs up saves before applying, injects atomically, and persists locally across restarts.</p>
        </div>
        <div style="min-width:240px;">
          <input id="tattooPresetSearch" type="text" placeholder="Filter theme, motif, or style..." oninput="renderTattooPresets()" />
        </div>
      </div>
      <div class="row" style="justify-content:space-between; margin-top:10px; margin-bottom:6px;">
        <div id="tattooStylePills" class="pills" style="margin-bottom:0;">
          <button id="pillStyleAll" class="pill-btn active" onclick="setTattooStyle('', this)">All Themes (14)</button>
          <button id="pillStyleGrey" class="pill-btn" onclick="setTattooStyle('greyscale', this)">Greyscale (7)</button>
          <button id="pillStyleColor" class="pill-btn" onclick="setTattooStyle('color', this)">Full Color (5)</button>
          <button id="pillStyleBlack" class="pill-btn" onclick="setTattooStyle('blackwork', this)">Blackwork (2)</button>
        </div>
        <div class="row" style="gap:12px; margin-bottom:0;">
          <label class="toggle" style="font-size:12px; color:var(--muted);">
            Ink Shader:
            <select id="tattooColorMode" style="width:auto; padding:4px 8px; font-size:12px;">
              <option value="auto" selected>Auto (Match Preset)</option>
              <option value="2">Grayscale (_grayscale)</option>
              <option value="1">Black &amp; White (_bw)</option>
              <option value="4">B&amp;W Faded (_bw_faded)</option>
              <option value="0">Full Color (_color)</option>
              <option value="3">Color Faded (_color_faded)</option>
              <option value="5">Blue Tint (_tint_blue)</option>
              <option value="6">Red Tint (_tint_red)</option>
              <option value="7">Green Tint (_tint_green)</option>
            </select>
          </label>
          <label class="toggle" style="font-size:12px; color:var(--muted);">
            <input id="chkTattooReplace" type="checkbox" checked />
            Replace existing (for Upper Body &amp; Sleeves; Full Body always replaces; + Add Legs appends)
          </label>
        </div>
      </div>
      <div id="tattooStatusBanner" class="banner" style="margin-top:8px;">
        Tattoo status: loading...
      </div>
      <div id="tattooPresetsGrid" class="preset-grid">
        <div class="stat-box">Loading tattoo presets...</div>
      </div>
    </div>

    <div class="grid">
      <div class="card">
        <div class="row" style="justify-content:space-between;">
          <h2 style="margin:0;">Placed Tattoos <span id="tattooSlotCount" style="color:var(--muted); font-weight:500;">0/100</span></h2>
          <div class="row" style="margin:0;">
            <button class="btn sm" onclick="loadTattooSlots()">Reload</button>
            <button class="btn danger sm" onclick="clearAllTattoos()">Clear All</button>
          </div>
        </div>
        <div class="tat-table-wrap" style="margin-top:10px;">
          <table class="tat-table">
            <thead><tr><th>#</th><th>Design</th><th>Zone</th><th>Pos / Scale / Rot</th><th>Action</th></tr></thead>
            <tbody id="tattooSlotsBody"><tr><td colspan="5" style="color:var(--muted);">Loading placed slots...</td></tr></tbody>
          </table>
        </div>
      </div>

      <div class="card">
        <h2>Inject Single Tattoo</h2>
        <p class="hint">Pick any manifest-verified artwork or enter a raw ID (<code>1..1163</code>). Leave X/Y/Scale blank to use the zone default.</p>
        <div class="row">
          <label class="field">Quick-Pick Artwork
            <select id="tatArtSelect" onchange="onArtPickChange()">
              <option value="">-- Select NBA 2K22 Artwork --</option>
            </select>
          </label>
        </div>
        <div class="row">
          <label class="field">Tattoo ID (1..1163) <input id="inTatId" type="number" min="1" max="1163" value="14" /></label>
          <label class="field">Zone
            <select id="inTatZone">
              <option value="0">0 - Left Arm</option>
              <option value="1">1 - Right Arm</option>
              <option value="2">2 - Chest</option>
              <option value="3">3 - Back</option>
              <option value="6">6 - Head / Neck</option>
              <option value="4">4 - Left Leg</option>
              <option value="5">5 - Right Leg</option>
            </select>
          </label>
          <label class="field">Ink Style
            <select id="inTatStyle">
              <option value="0" selected>0 - Full Color</option>
              <option value="2">2 - Grayscale</option>
              <option value="1">1 - Black &amp; White</option>
              <option value="3">3 - Color Faded</option>
              <option value="4">4 - B&amp;W Faded</option>
              <option value="5">5 - Blue Tint</option>
              <option value="6">6 - Red Tint</option>
              <option value="7">7 - Green Tint</option>
            </select>
          </label>
          <label class="field">Slot (opt) <input id="inTatSlot" type="number" min="0" max="99" placeholder="Auto" /></label>
        </div>
        <div class="row">
          <label class="field">X <input id="inTatX" type="number" step="0.05" min="-1" max="1" placeholder="Auto" /></label>
          <label class="field">Y <input id="inTatY" type="number" step="0.05" min="-1" max="1" placeholder="Auto" /></label>
          <label class="field">Scale <input id="inTatScale" type="number" step="0.05" min="0.1" max="5.0" placeholder="Auto" /></label>
          <label class="field">Rot <input id="inTatRot" type="number" step="5" min="0" max="360" value="0" /></label>
        </div>
        <button class="btn primary" onclick="injectSingleTattoo()">Inject Tattoo</button>
      </div>
    </div>

    <div class="grid">
      <div class="card">
        <h2>Offline Protection, Wardrobe Unlock &amp; Validation Bypass</h2>
        <p class="hint">Controls runtime offline safeguards: <strong>ValidateClothes Bypass</strong> (<code>0x140be4750</code>), <strong>Offline Neighborhood Guard</strong> (prevents Cancha Del Mar online-only bounce &amp; save lockout while keeping Practice Facility active), and <strong>Auto-Unlock Native Wardrobe</strong>.</p>
        <label class="toggle">
          <input id="chkBypassClothes" type="checkbox" onchange="saveConfig()" />
          <strong>Enable ValidateClothes Bypass</strong>
        </label>
        <label class="toggle" style="margin-top:8px;">
          <input id="chkNeighborhoodGuard" type="checkbox" checked onchange="saveConfig()" />
          <strong>Offline Neighborhood Guard (Prevent Save Lockout)</strong>
        </label>
        <label class="toggle" style="margin-top:8px;">
          <input id="chkAutoUnlockWardrobe" type="checkbox" checked onchange="syncAutoUnlockWardrobe(this.checked)" />
          <strong>Auto-Unlock All Native Wardrobe &amp; Accessories</strong>
        </label>
        <p id="clothesStatus" class="hint" style="margin-top:8px;">Runtime patch status: -</p>
        <p id="nbhGuardStatus" class="hint" style="margin-top:4px;">Neighborhood Guard: -</p>
      </div>

      <div class="card">
        <h2>Add Purchased Item CRC (<code>cd + 0x924</code>)</h2>
        <p class="hint">Injects an item CRC32 into local <code>CAREERMODE_PURCHASED_DATA</code> slots (up to 64 slots per category).</p>
        <div class="row">
          <label class="field">Category (0..31) <input id="inPurCat" type="number" min="0" max="31" value="0" /></label>
          <label class="field">Item CRC (hex/dec) <input id="inPurCrc" type="text" placeholder="0x1234ABCD" /></label>
        </div>
        <button class="btn secondary" onclick="addPurchasedCrc()">Add to Purchased</button>
      </div>
    </div>

    <div class="card">
      <h2>Full Accessories, Shoes &amp; Tattoos Integration (Option 2)</h2>
      <ul class="checklist">
        <li><span>1. <strong>Web Studio Tab 4 (Accessories &amp; Gear)</strong></span><span>Edit headbands, arm/leg sleeves, compression tights, socks &amp; shoes live or offline with 1-click presets</span></li>
        <li><span>2. <strong>Player Editor+ (<code>F8</code> Hook) &amp; NBA 2K22 Tools</strong></span><span>Unlocks headband &amp; shoe brands in the native editor; optional external Win32 tool for full roster edits</span></li>
        <li><span>3. <strong>Folder <code>NBA 2K22/mods/</code> (Looyh Hook)</strong></span><span>Place custom shoes, HD tattoos, and cyberface/jersey IFF packs without altering base <code>0A..3N</code> archives</span></li>
      </ul>
    </div>
  </section>

  <!-- TAB 6 -->
  <section id="tabMods" class="tab-pane">
    <div class="grid">
      <div class="card">
        <h2>Option 2 &amp; CrossOver Component Checklist</h2>
        <ul id="envChecklist" class="checklist"><li>Loading status...</li></ul>
      </div>

      <div class="card">
        <h2>NLSC Community Drop &amp; Sync Guide</h2>
        <p class="hint">Download official Looyh archives via your macOS browser into <code>nlsc_drop/</code>, or run <code>fetch_nlsc_chrome.mjs</code>, then execute:</p>
        <ul class="checklist">
          <li><span><strong>NBA 2K22 Hook v0.0.16</strong> (<code>NBA2K22_Hook_V0.0.16.zip</code>)</span><span>NLSC Downloads / Thread <code>t=112894</code></span></li>
          <li><span><strong>Plugin Script Pack v1.0</strong> (<code>Scripts.zip</code>)</span><span>NLSC NBA 2K22 Modding Thread</span></li>
          <li><span><strong>NBA 2K22 Tools v1.0.1</strong> (<code>NBA2K22_Tools_Setup_V1.0.1.exe</code>)</span><span>NLSC Category 253 (Optional with Web Studio)</span></li>
        </ul>
        <p class="hint" style="margin-top:10px;">After placing archives into <code>nlsc_drop/</code>, run in Terminal:</p>
        <pre class="logbox" style="max-height:140px;">./scripts/install_nlsc_mods.sh
./scripts/launch_nba2k22.sh --backend dxmt
# If the F8 overlay renders blank under DXMT:
./scripts/launch_nba2k22.sh --backend dxvk</pre>
      </div>
    </div>
  </section>
</main>

<div id="toast" class="toast"></div>

<script>
let catalog = [];
let tattooPresets = [];
let tattooScopes = {};
let tattooZonesMeta = [];
let tattooStyleFilter = "";
let accSchema = null;
let accDirty = false;
let accLoadedLiveOnce = false;
let wardrobeCatalogLoaded = false;
let wardrobeStateLoadedOnce = false;
let wardrobePageOffset = 0;
let wardrobeLastTotalFiltered = 0;
const WARDROBE_PAGE_SIZE = 120;
let editingInputs = new Set();

function escapeHtml(s) {
  return String(s === undefined || s === null ? "" : s)
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;");
}

function syncAutoUnlockWardrobe(checked) {
  const c1 = document.getElementById("chkWardrobeAutoUnlock");
  const c2 = document.getElementById("chkAutoUnlockWardrobe");
  if (c1) c1.checked = !!checked;
  if (c2) c2.checked = !!checked;
  saveConfig();
}

function val(id) { return document.getElementById(id).value; }
function setVal(id, v) { document.getElementById(id).value = v; }

function showToast(msg) {
  const el = document.getElementById("toast");
  el.textContent = msg;
  el.style.display = "block";
  clearTimeout(window.__toastTimer);
  window.__toastTimer = setTimeout(() => { el.style.display = "none"; }, 3500);
}

document.querySelectorAll("nav.tabs button").forEach(btn => {
  btn.addEventListener("click", () => {
    document.querySelectorAll("nav.tabs button").forEach(b => b.classList.remove("active"));
    document.querySelectorAll(".tab-pane").forEach(p => p.classList.remove("active"));
    btn.classList.add("active");
    document.getElementById(btn.dataset.tab).classList.add("active");
  });
});

["inSP","inVC","inMT","inTokens","inB0","inB1","inB2","inB3","inBExtra","inSceneId"].forEach(id => {
  const el = document.getElementById(id);
  el.addEventListener("focus", () => editingInputs.add(id));
  el.addEventListener("blur", () => editingInputs.delete(id));
});

async function sendCmd(payload) {
  try {
    const r = await fetch("/api/command", {
      method: "POST",
      headers: {"Content-Type": "application/json"},
      body: JSON.stringify(payload)
    });
    const d = await r.json();
    showToast(d.message || "Command sent");
    setTimeout(pollState, 300);
  } catch (e) {
    showToast("Error: " + e);
  }
}

function runMaxAll() {
  sendCmd({
    action: "max_all",
    include_ovr: document.getElementById("chkMaxAllOvr").checked ? 1 : 0,
    unlock_all_caps: document.getElementById("chkMaxAllUnlockCaps").checked ? 1 : 0
  });
}

function saveConfig() {
  const cWardrobe = document.getElementById("chkAutoUnlockWardrobe") || document.getElementById("chkWardrobeAutoUnlock");
  const cGuard = document.getElementById("chkNeighborhoodGuard");
  sendCmd({
    action: "set_config",
    cutscene_bridge: document.getElementById("chkCutsceneBridge").checked ? 1 : 0,
    bypass_validate_clothes: document.getElementById("chkBypassClothes").checked ? 1 : 0,
    freeze_sp: document.getElementById("chkFreezeSP").checked ? 1 : 0,
    freeze_sp_val: +val("inSP") || 9999999,
    freeze_vc: document.getElementById("chkFreezeVC").checked ? 1 : 0,
    freeze_vc_val: +val("inVC") || 9999999,
    auto_max_badges: document.getElementById("chkAutoBadges").checked ? 1 : 0,
    offline_store_purchase: document.getElementById("chkOfflineStore").checked ? 1 : 0,
    max_all_include_ovr: document.getElementById("chkMaxAllOvr").checked ? 1 : 0,
    offline_neighborhood_guard: cGuard ? (cGuard.checked ? 1 : 0) : 1,
    auto_unlock_wardrobe: cWardrobe ? (cWardrobe.checked ? 1 : 0) : 1
  });
}

function autoMaxBadges() {
  sendCmd({ action: "max_badges_auto" });
}

function applyBadges() {
  sendCmd({
    action: "set_badges",
    finishing: +val("inB0"),
    shooting: +val("inB1"),
    playmaking: +val("inB2"),
    defense: +val("inB3"),
    extra_per_cat: +val("inBExtra")
  });
}

function triggerScene(id) {
  setVal("inSceneId", id);
  sendCmd({ action: "queue_scene", slot: val("inSceneSlot"), scene_id: id });
}

function addPurchasedCrc() {
  const raw = val("inPurCrc").trim();
  const parsed = raw.startsWith("0x") || raw.startsWith("0X") ? parseInt(raw, 16) : parseInt(raw, 10);
  if (!parsed || Number.isNaN(parsed)) { showToast("Invalid CRC value"); return; }
  sendCmd({ action: "add_purchased_crc", category: +val("inPurCat"), crc: parsed >>> 0 });
}

async function backupSaves() {
  try {
    const r = await fetch("/api/backup", { method: "POST" });
    const d = await r.json();
    showToast(d.ok ? ("Backup completed: " + d.output) : ("Backup failed: " + d.error));
  } catch (e) {
    showToast("Backup failed: " + e);
  }
}

function modeName(m) {
  if (m === 1) return "1 (Franchise / MyLEAGUE)";
  if (m === 3) return "3 (MYCAREER Online)";
  if (m === 4) return "4 (CAREEROFFLINE)";
  if (m === 5) return "5 (MYTEAM)";
  return m ? String(m) : "Menu / No Mode Active";
}

function yesNo(v, okLabel="Active", noLabel="Missing") {
  return v ? `<span style="color:#86efac;">${okLabel}</span>` : `<span style="color:#fca5a5;">${noLabel}</span>`;
}

async function pollState() {
  try {
    const r = await fetch("/api/state");
    const d = await r.json();
    const alive = !!d.bridge_alive;
    const st = d.state || {};
    const cfg = d.config || {};
    const env = d.env || {};

    const pBridge = document.getElementById("pillBridge");
    pBridge.textContent = alive ? `Bridge: Live (PID ${st.pid || "?"})` : "Bridge: Game Not Running";
    pBridge.className = "pill " + (alive ? "ok" : "off");

    document.getElementById("pillMode").textContent = "Mode: " + modeName(st.real_mode);
    const pHook = document.getElementById("pillHook");
    pHook.textContent = "Cutscene Hook: " + (st.hook_gamemode_ok ? "Installed" : (alive ? "Error" : "Ready"));
    pHook.className = "pill " + (st.hook_gamemode_ok ? "ok" : "info");
    const storeHooksReady = !!(st.hook_cart_ok && st.hook_anim_sync_ok && st.hook_inv_reset_ok);
    const pCart = document.getElementById("pillCartHook");
    pCart.textContent = "Store Cart Hook: " + (storeHooksReady ? "Installed" : (alive ? "Restart Game" : "Ready"));
    pCart.className = "pill " + (storeHooksReady ? "ok" : (alive ? "warn" : "info"));

    const tatHooksReady = !!(st.hook_tattoo_provider_ok && st.hook_tattoo_live_ok);
    const pTat = document.getElementById("pillTattooHook");
    pTat.textContent = "Tattoo Hook: " + (tatHooksReady ? "Installed" : (alive ? "Restart Game" : "Ready"));
    pTat.className = "pill " + (tatHooksReady ? "ok" : (alive ? "warn" : "info"));

    const tat = st.tattoos || {};
    const tatCount = tat.count !== undefined ? tat.count : "-";
    const tatPreset = tat.active_preset || "None";
    const tatScope = tat.active_scope ? (" (" + tat.active_scope + ")") : "";
    const tatBanner = document.getElementById("tattooStatusBanner");
    if (alive && !tatHooksReady) {
      tatBanner.textContent = "Restart NBA 2K22 to activate the Live 3D Tattoo Hooks in dinput8.dll. Presets applied now are saved to offline_tattoos.txt for automatic load.";
    } else if (alive) {
      tatBanner.textContent = `Live Tattoo Hooks OK • Active: ${tatCount}/100 (${tatPreset}${tatScope}) • GPU RTs: ${tat.rts_ready ? "Active" : "On Spawn"} • Render hits: ${tat.live_hits || 0}. Enter/re-enter Appearance, Practice, or an NBA Game to refresh the 3D model.`;
    } else {
      tatBanner.textContent = "Offline Mode Ready — applying a preset updates offline_tattoos.txt & automatically loads all slots on your next NBA 2K22 launch.";
    }

    document.getElementById("chkCutsceneBridge").checked = !!cfg.cutscene_bridge;
    document.getElementById("chkBypassClothes").checked = !!cfg.bypass_validate_clothes;
    document.getElementById("chkFreezeSP").checked = !!cfg.freeze_sp;
    document.getElementById("chkFreezeVC").checked = !!cfg.freeze_vc;
    document.getElementById("chkAutoBadges").checked = !!cfg.auto_max_badges;
    document.getElementById("chkOfflineStore").checked = (cfg.offline_store_purchase === undefined) ? true : !!cfg.offline_store_purchase;
    document.getElementById("chkMaxAllOvr").checked = (cfg.max_all_include_ovr === undefined) ? true : !!cfg.max_all_include_ovr;
    const guardOn = (cfg.offline_neighborhood_guard === undefined) ? true : !!cfg.offline_neighborhood_guard;
    const autoWOn = (cfg.auto_unlock_wardrobe === undefined) ? true : !!cfg.auto_unlock_wardrobe;
    const elGuardChk = document.getElementById("chkNeighborhoodGuard");
    if (elGuardChk) elGuardChk.checked = guardOn;
    const elW1 = document.getElementById("chkWardrobeAutoUnlock");
    if (elW1) elW1.checked = autoWOn;
    const elW2 = document.getElementById("chkAutoUnlockWardrobe");
    if (elW2) elW2.checked = autoWOn;

    const tk = st.tkworld || {};
    const guardBlocks = tk.neighborhood_blocks || 0;
    const guardHeals = tk.story_event_heals || 0;
    const guardText = `Neighborhood Guard: ${guardOn ? "Active" : "Off"} • Lockouts blocked: ${guardBlocks} | STORY_EVENT heals: ${guardHeals}`;
    const elGuardDash = document.getElementById("nbhGuardDashStatus");
    if (elGuardDash) elGuardDash.textContent = guardText;
    const elGuardTab5 = document.getElementById("nbhGuardStatus");
    if (elGuardTab5) elGuardTab5.textContent = guardText;

    const wd = st.wardrobe || {};
    const wdBanner = document.getElementById("wardrobeStatusBanner");
    if (wdBanner) {
      if (alive && st.wardrobe === undefined) {
        wdBanner.textContent = "Restart NBA 2K22 to activate the Native Wardrobe Unlock & Equip bridge in dinput8.dll.";
      } else if (alive && wd.unlocked) {
        wdBanner.textContent = `Native Wardrobe Ready \u2022 Unlocked ${wd.unlocked_count || 0}/${wd.wearable_total || 0} wearable items | UserInventory: ${wd.user_inv_count || 0} | ${wd.last_msg || ""}`;
        if (!wardrobeStateLoadedOnce) {
          wardrobeStateLoadedOnce = true;
          loadWardrobeState(true);
        }
        if (wd.catalog_ready && !wardrobeCatalogLoaded) {
          loadWardrobeCatalog(false);
        }
      } else if (alive) {
        wdBanner.textContent = wd.sigs_ok
          ? "Load a MyCAREER save to auto-unlock all wearable store items & export the wardrobe catalog."
          : "Restart NBA 2K22 if wardrobe signatures did not verify on launch.";
      } else {
        wdBanner.textContent = "Launch NBA 2K22 & load MyCAREER to unlock all accessories, shoes, and clothes into UserInventory and edit EquipData closets.";
      }
    }

    const prog = st.progression || {};
    const elStatOvr = document.getElementById("statOVR");
    const elOvrInfo = document.getElementById("ovrLiveInfo");
    if (alive && (!st.progression || prog.sigs_ok === false)) {
      if (elStatOvr) elStatOvr.textContent = "Restart Game";
      if (elOvrInfo) elOvrInfo.textContent = "Restart NBA 2K22 to activate the new 99 OVR progression support in dinput8.dll.";
    } else if (prog.valid) {
      if (elStatOvr) elStatOvr.textContent = `${prog.ovr} OVR (${prog.attrs_at_cap}/${prog.attrs_total} capped, ${prog.upgrades_left} left)`;
      if (elOvrInfo) elOvrInfo.textContent = `Live OVR: ${prog.ovr} • Attributes at Cap: ${prog.attrs_at_cap}/${prog.attrs_total} • Remaining Upgrades: ${prog.upgrades_left} • EndGame Progress: ${Number(prog.endgame_progress || 0).toFixed(1)}`;
    } else {
      if (elStatOvr) elStatOvr.textContent = "-";
      if (elOvrInfo) elOvrInfo.textContent = "Live OVR status: load a MyCAREER save to inspect or upgrade to 99 OVR.";
    }

    const acc = st.accessories || {};
    const accBanner = document.getElementById("accStatusBanner");
    if (accBanner) {
      if (alive && st.accessories === undefined) {
        accBanner.textContent = "Restart NBA 2K22 to activate live PLAYERDATA Accessories editing in dinput8.dll. Changes saved now still write to offline_accessories.txt for automatic load on launch.";
      } else if (alive && acc.live_valid) {
        accBanner.textContent = `Live Accessories Ready \u2022 Synced ${acc.pd_count || 1} PlayerData | Saved fields: ${acc.saved_count || 0} (${acc.active_preset || "custom"}) | Auto-reapply: ${acc.auto_apply ? "On" : "Off"}.`;
        if (!accLoadedLiveOnce && !accDirty) {
          accLoadedLiveOnce = true;
          loadAccessoriesState(true);
        }
      } else if (alive) {
        accBanner.textContent = "Load a MyCAREER save & enter Locker, Practice, or Neighborhood so MyPLAYER PLAYERDATA is active in memory (saved presets auto-apply on load).";
      } else {
        accBanner.textContent = "Offline Mode Ready \u2014 applying or loading a preset saves to offline_accessories.txt and auto-applies on your next MyCAREER load.";
      }
    }

    const store = st.store || {};
    document.getElementById("storeLiveInfo").textContent = alive
      ? (storeHooksReady
        ? `Store & Anim Hooks active • Purchases: ${store.purchases_ok || 0} | Items granted: ${store.items_granted || 0} | Saved Store CRCs: ${store.saved_store_crcs || 0} | Saved Anim CRCs: ${store.saved_anim_crcs || 0}`
        : "Restart NBA 2K22 to activate the updated Store Cart + Animation/Inventory Persistence Hooks in dinput8.dll.")
      : "Offline Store & Animation Hooks: Ready (will activate on next game launch).";

    const cur = st.currency || {};
    document.getElementById("statSP").textContent = cur.sp_valid ? Number(cur.offline_sp).toLocaleString() : "-";
    document.getElementById("statVC").textContent = cur.vc_valid ? Number(cur.vc).toLocaleString() : "-";

    const bg = st.badges || {};
    if (bg.valid) {
      const equipSummary = (bg.commit_hook_ok !== undefined)
        ? ` | Equipped: ${bg.equipped_count || 0} badges (${bg.equipped_pts || 0} pts) | Offline Commit Hook: ${bg.commit_hook_ok ? "OK" : "Restart Game"} (commits=${bg.commits || 0}, restores=${bg.restores || 0})`
        : "";
      if (bg.meta_valid && Array.isArray(bg.potential)) {
        const paired = bg.earned.map((v, i) => `${v}/${bg.potential[i]}`);
        document.getElementById("statBadges").textContent = paired.join(" \u00b7 ");
        document.getElementById("badgeLiveInfo").textContent =
          `Earned/Potential: [${paired.join(", ")}] | Max Spendable: [${(bg.max_spendable || []).join(", ")}] | Extra: [${bg.extra.join(", ")}] | Pool: ${bg.extra_pool}/255${equipSummary}`;
      } else if (alive && bg.sigs_ok === undefined) {
        document.getElementById("statBadges").textContent = bg.earned.join(" / ");
        document.getElementById("badgeLiveInfo").textContent =
          `Earned: [${bg.earned.join(", ")}] | Extra: [${bg.extra.join(", ")}] | Pool: ${bg.extra_pool} \u2014 Restart NBA 2K22 to activate exact full-fill badge auto-calculation in dinput8.dll.`;
      } else {
        document.getElementById("statBadges").textContent = bg.earned.join(" / ");
        document.getElementById("badgeLiveInfo").textContent =
          `Earned: [${bg.earned.join(", ")}] | Extra: [${bg.extra.join(", ")}] | Pool: ${bg.extra_pool}/255${equipSummary}`;
      }
    } else {
      document.getElementById("statBadges").textContent = "-";
      document.getElementById("badgeLiveInfo").textContent = "Live badge status: load a MyCAREER save to read/modify.";
    }

    const sy = st.story || {};
    const totalHits = (sy.hits_dir_story||0) + (sy.hits_story_env||0) + (sy.hits_director2||0) + (sy.hits_timeline||0);
    document.getElementById("statHits").textContent = totalHits.toLocaleString();
    document.getElementById("hitDirStory").textContent = sy.hits_dir_story || 0;
    document.getElementById("hitStoryEnv").textContent = sy.hits_story_env || 0;
    document.getElementById("hitDirector2").textContent = sy.hits_director2 || 0;
    document.getElementById("hitTimeline").textContent = sy.hits_timeline || 0;
    document.getElementById("lastCutsceneRa").textContent = "Last intercepted RA: " + (sy.last_cutscene_ra || "-");
    document.getElementById("storyStateInfo").textContent = sy.valid
      ? `IsPreludeOver=${sy.prelude_over} | OnCourt=${sy.oncourt_scene} | PreGame=${sy.pregame_scene} | QueuedStory=${sy.queued_scene}`
      : "StoryData not active yet (load a MyCAREER save first)";

    document.getElementById("lastStatusText").textContent = "Last status: " + (st.last_status || "-");
    document.getElementById("clothesStatus").textContent =
      `ValidateClothes Signature: ${st.sig_validate_clothes_ok ? "Verified" : "Waiting for Game"} | Bypass active: ${st.validate_clothes_bypassed ? "Yes" : "No"}`;

    const ur = env.user_reg || {};
    const liveHook = st.nba2k_hook_loaded ? " • LIVE LOADED" : "";
    const packCount = (env.mod_packs || []).length;
    document.getElementById("envChecklist").innerHTML = [
      `<li><span>Companion Proxy DLL (<code>NBA 2K22/dinput8.dll</code>)</span><span>${yesNo(env.companion_dinput8, "Installed")}</span></li>`,
      `<li><span>Looyh Hook Loader + Core (<code>NBA2K_Hook.dll</code>)</span><span>${yesNo((env.hook_d3d11 || env.hook_chained_dinput8) && env.nba2k_hook_dll, (env.hook_d3d11 ? "d3d11.dll" : "looyh_dinput8.dll") + " + Hook" + liveHook, "Waiting for NLSC drop")}</span></li>`,
      `<li><span>Folder <code>NBA2K_Hook</code> (Plugins &amp; Scripts)</span><span>${yesNo(env.hook_folder, (env.plugin_files||[]).length + " plugins, " + (env.script_files||[]).length + " scripts", "Waiting for NLSC drop")}</span></li>`,
      `<li><span>Folder <code>mods/</code></span><span>${yesNo(env.mods_folder, packCount ? (packCount + (packCount === 1 ? " pack installed" : " packs installed")) : "Ready")}</span></li>`,
      `<li><span>NBA 2K22 Tools (<code>tools/NBA2K22_Tools</code>)</span><span>${yesNo(env.tools_exe_exists, (env.tools_exe_name || "Installed") + " (Native Win32 C++ — no .NET/WPF needed)", "Not found")}</span></li>`,
      `<li><span><code>user.reg</code> AppDefaults NBA2K22.exe</span><span>${yesNo(ur.appdefault_section && ur.dinput8 === "native,builtin", "dinput8" + (ur.d3d11 ? "+d3d11" : ""))}</span></li>`,
      `<li><span><code>VideoSettings.cfg</code> WINDOWMODE</span><span>${env.windowmode === 1 ? '<span style="color:#86efac;">1 (Borderless)</span>' : '<span style="color:#fde68a;">' + env.windowmode + '</span>'}</span></li>`,
      `<li><span>Contents of <code>nlsc_drop/</code></span><span>${(env.drop_files||[]).length ? env.drop_files.join(", ") : "Empty"}</span></li>`
    ].join("");
  } catch (e) {}
}

async function refreshLog() {
  try {
    const r = await fetch("/api/log");
    const t = await r.text();
    const box = document.getElementById("logBox");
    box.textContent = t;
    box.scrollTop = box.scrollHeight;
  } catch (e) {}
}

async function loadScenes() {
  try {
    const r = await fetch("/api/scenes");
    const d = await r.json();
    catalog = d.scenes || [];
    const cats = [...new Set(catalog.map(s => s.category))].sort();
    const sel = document.getElementById("sceneCat");
    cats.forEach(c => {
      const opt = document.createElement("option");
      opt.value = c; opt.textContent = c; sel.appendChild(opt);
    });
    renderScenes();
  } catch (e) {
    document.getElementById("sceneList").textContent = "Failed to load scenes_catalog.json";
  }
}

function renderScenes() {
  const q = document.getElementById("sceneSearch").value.trim().toUpperCase();
  const cat = document.getElementById("sceneCat").value;
  const filtered = catalog.filter(s => {
    if (cat && s.category !== cat) return false;
    if (!q) return true;
    return s.name.toUpperCase().includes(q) || String(s.id) === q;
  }).slice(0, 120);

  const el = document.getElementById("sceneList");
  if (!filtered.length) {
    el.innerHTML = '<div class="scene-item"><span>No matching scenes found.</span></div>';
    return;
  }
  el.innerHTML = filtered.map(s => `
    <div class="scene-item">
      <div>
        <strong>#${s.id}</strong> <code>${s.name}</code>
        <div class="scene-meta">${s.category} • ${s.hash}</div>
      </div>
      <button class="btn secondary" onclick="triggerScene(${s.id})">Queue</button>
    </div>
  `).join("");
}

async function loadTattooPresets() {
  try {
    const r = await fetch("/api/tattoos/presets");
    const d = await r.json();
    tattooPresets = d.presets || [];
    tattooScopes = d.scopes || {};
    tattooZonesMeta = d.zones || [];
    const nTotal = tattooPresets.length;
    const nGrey = tattooPresets.filter(p => (p.style || "").toLowerCase() === "greyscale").length;
    const nColor = tattooPresets.filter(p => (p.style || "").toLowerCase() === "color").length;
    const nBlack = tattooPresets.filter(p => (p.style || "").toLowerCase() === "blackwork").length;
    const elTot = document.getElementById("tattooThemeTotal");
    if (elTot) elTot.textContent = String(nTotal);
    const pAll = document.getElementById("pillStyleAll");
    if (pAll) pAll.textContent = `All Themes (${nTotal})`;
    const pGrey = document.getElementById("pillStyleGrey");
    if (pGrey) pGrey.textContent = `Greyscale (${nGrey})`;
    const pColor = document.getElementById("pillStyleColor");
    if (pColor) pColor.textContent = `Full Color (${nColor})`;
    const pBlack = document.getElementById("pillStyleBlack");
    if (pBlack) pBlack.textContent = `Blackwork (${nBlack})`;
    const sel = document.getElementById("tatArtSelect");
    if (sel && sel.options.length <= 1) {
      (d.catalog || []).forEach(item => {
        const opt = document.createElement("option");
        opt.value = String(item.id);
        opt.textContent = `#${item.id} — ${item.label} (${item.name})`;
        sel.appendChild(opt);
      });
    }
    renderTattooPresets();
  } catch (e) {
    document.getElementById("tattooPresetsGrid").innerHTML = '<div class="stat-box">Failed to load tattoo presets.</div>';
  }
}

function setTattooStyle(style, btn) {
  tattooStyleFilter = style || "";
  document.querySelectorAll("#tattooStylePills .pill-btn").forEach(b => b.classList.remove("active"));
  if (btn) btn.classList.add("active");
  renderTattooPresets();
}

function renderTattooPresets() {
  const q = (document.getElementById("tattooPresetSearch").value || "").trim().toLowerCase();
  const filtered = tattooPresets.filter(p => {
    if (tattooStyleFilter && (p.style || "").toLowerCase() !== tattooStyleFilter) return false;
    if (!q) return true;
    const hay = [p.id, p.name, p.subtitle, p.style, ...(p.highlights || [])].join(" ").toLowerCase();
    return hay.includes(q);
  });
  const grid = document.getElementById("tattooPresetsGrid");
  if (!filtered.length) {
    grid.innerHTML = '<div class="stat-box">No matching tattoo presets found.</div>';
    return;
  }
  grid.innerHTML = filtered.map(p => {
    const sc = p.scopes || {};
    const hl = (p.highlights || []).slice(0, 4).map(h => `<li>${h}</li>`).join("");
    return `
      <div class="preset-card" style="border-top: 3px solid ${p.accent || '#f97316'};">
        <div class="preset-title-row">
          <h3>${p.name}</h3>
          <span class="preset-style-tag">${p.style}</span>
        </div>
        <div class="scene-meta">${p.subtitle}</div>
        <ul class="preset-highlights">${hl}</ul>
        <div class="scope-row">
          <button class="btn primary sm" onclick="applyTattooPreset('${p.id}','upper_body')">Upper Body (${sc.upper_body || 65})</button>
          <button class="btn secondary sm" onclick="applyTattooPreset('${p.id}','full_body')">Full Body (${sc.full_body || 95})</button>
          <button class="btn sm" onclick="applyTattooPreset('${p.id}','sleeves_only')">Sleeves (${sc.sleeves_only || 30})</button>
          <button class="btn good sm" onclick="applyTattooPreset('${p.id}','legs_addon')">+ Add Legs (${sc.legs_addon || 30})</button>
        </div>
      </div>
    `;
  }).join("");
}

async function applyTattooPreset(presetId, scope) {
  const chkReplace = document.getElementById("chkTattooReplace").checked;
  const replace = (scope === "full_body") ? true : (scope === "legs_addon" ? false : chkReplace);
  const colorModeEl = document.getElementById("tattooColorMode");
  const colorStyle = colorModeEl ? colorModeEl.value : "auto";
  showToast(`Applying ${presetId} (${scope})...`);
  try {
    const r = await fetch("/api/tattoos/presets/apply", {
      method: "POST",
      headers: {"Content-Type": "application/json"},
      body: JSON.stringify({ preset_id: presetId, scope: scope, replace: replace, color_style: colorStyle, backup: true })
    });
    const d = await r.json();
    showToast(d.ok ? (d.message || "Tattoo pack applied") : ("Error: " + (d.error || "apply failed")));
    setTimeout(() => { pollState(); loadTattooSlots(); }, 350);
  } catch (e) {
    showToast("Apply failed: " + e);
  }
}

async function clearAllTattoos() {
  try {
    const r = await fetch("/api/tattoos/clear", { method: "POST", headers: {"Content-Type": "application/json"}, body: "{}" });
    const d = await r.json();
    showToast(d.ok ? (d.message || "Cleared all tattoos") : ("Error: " + d.error));
    setTimeout(() => { pollState(); loadTattooSlots(); }, 350);
  } catch (e) {
    showToast("Clear failed: " + e);
  }
}

function onArtPickChange() {
  const v = document.getElementById("tatArtSelect").value;
  if (v) document.getElementById("inTatId").value = v;
}

async function injectSingleTattoo() {
  const tid = parseInt(val("inTatId"), 10);
  const zid = parseInt(val("inTatZone"), 10);
  const styleVal = parseInt(val("inTatStyle") || "0", 10) || 0;
  if (!tid || Number.isNaN(tid)) { showToast("Enter a valid Tattoo ID (1..1163)"); return; }
  const payload = { tattoo_id: tid, zone: zid, style: styleVal, rotation: parseFloat(val("inTatRot") || "0") || 0 };
  if (val("inTatX") !== "") payload.x = parseFloat(val("inTatX"));
  if (val("inTatY") !== "") payload.y = parseFloat(val("inTatY"));
  if (val("inTatScale") !== "") payload.scale = parseFloat(val("inTatScale"));
  if (val("inTatSlot") !== "") payload.slot = parseInt(val("inTatSlot"), 10);
  try {
    const r = await fetch("/api/tattoos/inject", {
      method: "POST",
      headers: {"Content-Type": "application/json"},
      body: JSON.stringify(payload)
    });
    const d = await r.json();
    showToast(d.ok ? (d.message || "Tattoo injected") : ("Error: " + d.error));
    setTimeout(() => { pollState(); loadTattooSlots(); }, 350);
  } catch (e) {
    showToast("Inject failed: " + e);
  }
}

async function removeTattooSlot(slotIdx) {
  try {
    const r = await fetch("/api/tattoos/remove", {
      method: "POST",
      headers: {"Content-Type": "application/json"},
      body: JSON.stringify({ slot: slotIdx })
    });
    const d = await r.json();
    showToast(d.ok ? (d.message || "Tattoo removed") : ("Error: " + d.error));
    setTimeout(() => { pollState(); loadTattooSlots(); }, 350);
  } catch (e) {
    showToast("Remove failed: " + e);
  }
}

async function loadTattooSlots() {
  try {
    const r = await fetch("/api/tattoos/slots");
    const d = await r.json();
    const slots = d.slots || [];
    document.getElementById("tattooSlotCount").textContent = `${d.count || 0}/${d.max_slots || 100}`;
    const body = document.getElementById("tattooSlotsBody");
    if (!slots.length) {
      body.innerHTML = '<tr><td colspan="5" style="color:var(--muted);">No tattoos placed yet (0/100).</td></tr>';
      return;
    }
    body.innerHTML = slots.map(s => `
      <tr>
        <td>${s.slot}</td>
        <td><strong>#${s.id}</strong> ${s.label || s.name || ""} <span class="preset-style-tag" style="margin-left:4px;">${s.style_label || "Full Color"}</span></td>
        <td><code>${s.zone_name || s.zone}</code></td>
        <td>(${Number(s.x).toFixed(2)}, ${Number(s.y).toFixed(2)}) s=${Number(s.sx).toFixed(2)} r=${Math.round(Number(s.rot))}&deg;</td>
        <td><button class="btn danger sm" onclick="removeTattooSlot(${s.slot})">Remove</button></td>
      </tr>
    `).join("");
  } catch (e) {}
}

loadScenes();
loadAccessoriesSchema();
loadWardrobeState(true);
loadWardrobeCatalog(false);
loadTattooPresets();
loadTattooSlots();
pollState();
refreshLog();
setInterval(pollState, 1200);
setInterval(refreshLog, 3000);

async function loadWardrobeState(silent = true) {
  try {
    const r = await fetch("/api/wardrobe/state");
    const d = await r.json();
    if (!d.ok) return;
    const shoes = d.shoes || {};
    const shoeRow = document.getElementById("wardrobeShoesRow");
    if (shoeRow) {
      shoeRow.innerHTML =
        `Shoes: Home=<code>${escapeHtml(shoes.home || "-")}</code> | Away=<code>${escapeHtml(shoes.away || "-")}</code> | Street=<code>${escapeHtml(shoes.street || "-")}</code>`;
    }
    const closets = d.closets || {};
    const names = {
      "0": "NBA Home (Closet 0)",
      "1": "NBA Away (Closet 1)",
      "4": "Neighborhood / Street (Closet 4)",
      "2": "Pro-Am Home (Closet 2)",
      "3": "Pro-Am Away (Closet 3)"
    };
    const cont = document.getElementById("wardrobeEquippedContainer");
    if (!cont) return;
    const keys = ["0", "1", "4", "2", "3"];
    cont.innerHTML = keys.map(cid => {
      const rows = Array.isArray(closets[cid]) ? closets[cid] : [];
      const body = rows.length
        ? rows.map(item => `
            <div class="scene-item" style="padding:6px 4px;">
              <div>
                <code>${escapeHtml(item.asset || "(no asset)")}</code>
                <div class="scene-meta">Item ${escapeHtml(item.item_crc)} &bull; Slot ${escapeHtml(item.slot_crc)}</div>
              </div>
              <button class="btn danger sm" onclick="unequipWardrobeSlot(${cid}, '${escapeHtml(item.slot_crc)}')">Unequip</button>
            </div>
          `).join("")
        : '<div class="scene-meta" style="padding:4px 0;">Empty closet (no active accessories)</div>';
      return `
        <div class="preset-card">
          <div class="preset-title-row">
            <h3>${names[cid] || ("Closet " + cid)}</h3>
            <span class="preset-style-tag">${rows.length} item(s)</span>
          </div>
          ${body}
        </div>
      `;
    }).join("");
    if (!silent) showToast("Loaded equipped wardrobe closets");
  } catch (e) {}
}

function onWardrobeFilterChange() {
  wardrobePageOffset = 0;
  loadWardrobeCatalog(false);
}

function wardrobePrevPage() {
  if (wardrobePageOffset >= WARDROBE_PAGE_SIZE) {
    wardrobePageOffset -= WARDROBE_PAGE_SIZE;
    loadWardrobeCatalog(false);
  }
}

function wardrobeNextPage() {
  if (wardrobePageOffset + WARDROBE_PAGE_SIZE < wardrobeLastTotalFiltered) {
    wardrobePageOffset += WARDROBE_PAGE_SIZE;
    loadWardrobeCatalog(false);
  }
}

async function loadWardrobeCatalog(populateSlotsIfNeeded = false) {
  const qEl = document.getElementById("wardrobeSearch");
  const slotEl = document.getElementById("wardrobeSlotFilter");
  const q = qEl ? qEl.value.trim() : "";
  const slot = slotEl ? slotEl.value : "all";
  try {
    const params = new URLSearchParams({
      q: q,
      slot: slot,
      offset: String(wardrobePageOffset),
      limit: String(WARDROBE_PAGE_SIZE)
    });
    const r = await fetch("/api/wardrobe/catalog?" + params.toString());
    const d = await r.json();
    const metaEl = document.getElementById("wardrobeCatalogMeta");
    const listEl = document.getElementById("wardrobeCatalogList");
    if (!d.ok || !d.total) {
      if (metaEl) metaEl.textContent = "Catalog not exported yet (launch game & load MyCAREER, or click Unlock above).";
      if (listEl) listEl.innerHTML = '<div class="scene-item"><span>No catalog exported yet.</span></div>';
      return;
    }
    wardrobeCatalogLoaded = true;
    wardrobeLastTotalFiltered = d.filtered || 0;
    if (slotEl && slotEl.options.length <= 2 && d.slot_counts) {
      const slotKeys = Object.keys(d.slot_counts)
        .filter(k => k !== "all" && k !== "shoes")
        .sort((a, b) => Number(a) - Number(b));
      slotKeys.forEach(k => {
        const opt = document.createElement("option");
        opt.value = k;
        opt.textContent = `Body Slot ${k} (${d.slot_counts[k]})`;
        slotEl.appendChild(opt);
      });
    }
    const items = d.items || [];
    const endIdx = wardrobePageOffset + items.length;
    if (metaEl) {
      metaEl.textContent = d.filtered
        ? `Showing ${wardrobePageOffset + 1}-${endIdx} of ${d.filtered} matched (${d.total} total wearable)`
        : `0 matches (${d.total} total wearable)`;
    }
    if (!listEl) return;
    if (!items.length) {
      listEl.innerHTML = '<div class="scene-item"><span>No matching wearable items found.</span></div>';
      return;
    }
    listEl.innerHTML = items.map(it => {
      const badge = it.shoe ? "Shoes" : ("Slot " + (it.slot || 0));
      return `
        <div class="scene-item">
          <div>
            <strong>${escapeHtml(it.display_name || it.name || it.asset || it.crc)}</strong>
            <code>${escapeHtml(it.crc)}</code>
            <div class="scene-meta">${escapeHtml(badge)} &bull; ${escapeHtml(it.cat || "-")} &bull; asset: ${escapeHtml(it.asset || "-")}</div>
          </div>
          <button class="btn primary sm" title="Grant item to offline_inventory.txt, equip in MYPLAYER_EQUIP_DATA, and sync CAREERMODE_DATA" onclick="equipWardrobeItem('${escapeHtml(it.crc)}')">Equip</button>
        </div>
      `;
    }).join("");
  } catch (e) {}
}

async function unlockWardrobeNow() {
  showToast("Unlocking native MyPLAYER wardrobe...");
  try {
    const r = await fetch("/api/wardrobe/unlock", {
      method: "POST",
      headers: {"Content-Type": "application/json"},
      body: "{}"
    });
    const d = await r.json();
    showToast(d.ok ? (d.message || "Wardrobe unlock queued") : ("Error: " + (d.error || "failed")));
    setTimeout(() => { pollState(); loadWardrobeState(true); loadWardrobeCatalog(true); }, 600);
  } catch (e) {
    showToast("Unlock failed: " + e);
  }
}

async function refreshWardrobeState(silent = false) {
  try {
    const r = await fetch("/api/wardrobe/refresh", {
      method: "POST",
      headers: {"Content-Type": "application/json"},
      body: "{}"
    });
    const d = await r.json();
    if (!silent) showToast(d.message || "Refreshing wardrobe closets...");
    setTimeout(() => { pollState(); loadWardrobeState(false); loadWardrobeCatalog(false); }, 500);
  } catch (e) {
    showToast("Refresh failed: " + e);
  }
}

async function equipWardrobeItem(crc) {
  const closetSel = document.getElementById("wardrobeTargetCloset");
  const closet = closetSel ? parseInt(closetSel.value, 10) : -1;
  showToast(`Equipping ${crc}...`);
  try {
    const r = await fetch("/api/wardrobe/equip", {
      method: "POST",
      headers: {"Content-Type": "application/json"},
      body: JSON.stringify({ crc: crc, closet: closet })
    });
    const d = await r.json();
    showToast(d.ok ? (d.message || "Equipped") : ("Error: " + (d.error || "equip failed")));
    setTimeout(() => { pollState(); loadWardrobeState(true); }, 500);
  } catch (e) {
    showToast("Equip failed: " + e);
  }
}

async function unequipWardrobeSlot(closet, slotCrc) {
  showToast(`Unequipping ${slotCrc}...`);
  try {
    const r = await fetch("/api/wardrobe/unequip", {
      method: "POST",
      headers: {"Content-Type": "application/json"},
      body: JSON.stringify({ closet: closet, slot_crc: slotCrc })
    });
    const d = await r.json();
    showToast(d.ok ? (d.message || "Unequipped") : ("Error: " + (d.error || "unequip failed")));
    setTimeout(() => { pollState(); loadWardrobeState(true); }, 500);
  } catch (e) {
    showToast("Unequip failed: " + e);
  }
}

function getAccFieldMap() {
  const m = {};
  if (accSchema && Array.isArray(accSchema.fields)) {
    accSchema.fields.forEach(f => { m[f.key] = f; });
  }
  return m;
}

function renderAccessoryControlHtml(f) {
  if (!f) return "<div></div>";
  if (Array.isArray(f.options) && f.options.length > 0) {
    const opts = f.options.map(o => `<option value="${o.value}">${o.value} - ${o.label}</option>`).join("");
    return `<label class="field">${f.label}<select id="acc_${f.key}" onchange="onAccessoryFieldChange('${f.key}')">${opts}</select></label>`;
  }
  return `<label class="field">${f.label}<input id="acc_${f.key}" type="number" min="${f.min_val}" max="${f.max_val}" value="0" onchange="onAccessoryFieldChange('${f.key}')" /></label>`;
}

function renderAccessoriesUi() {
  if (!accSchema) return;
  const presets = accSchema.presets || [];
  const pGrid = document.getElementById("accPresetsGrid");
  if (pGrid) {
    pGrid.innerHTML = presets.map(p => {
      const hl = (p.highlights || []).slice(0, 4).map(h => `<li>${h}</li>`).join("");
      return `
        <div class="preset-card" style="border-top: 3px solid ${p.accent || '#38bdf8'};">
          <div class="preset-title-row">
            <h3>${p.name}</h3>
            <span class="preset-style-tag">preset</span>
          </div>
          <div class="scene-meta">${p.subtitle}</div>
          <ul class="preset-highlights">${hl}</ul>
          <div class="scope-row">
            <button class="btn primary sm" onclick="applyAccessoryPreset('${p.id}')">Apply Preset</button>
            <button class="btn sm" onclick="loadAccessoryPresetIntoForm('${p.id}')">Load into Form</button>
          </div>
        </div>
      `;
    }).join("");
  }

  const fmap = getAccFieldMap();
  const container = document.getElementById("accGroupsContainer");
  if (!container) return;
  container.innerHTML = (accSchema.groups || []).map(grp => {
    const gFields = (accSchema.fields || []).filter(f => f.group === grp.id);
    const consumed = new Set();
    const pairedHtml = [];
    const miscFields = [];

    gFields.forEach(f => {
      if (f.key === "HEADBAND") {
        consumed.add("HEADBAND");
        consumed.add("HEADBAND_LOGO_POSITION");
        consumed.add("HEADBAND_FREQUENCY");
        pairedHtml.push(
          `<div class="acc-paired-row">` +
          renderAccessoryControlHtml(f) +
          renderAccessoryControlHtml(fmap["HEADBAND_LOGO_POSITION"]) +
          `<div></div>` +
          renderAccessoryControlHtml(fmap["HEADBAND_FREQUENCY"]) +
          `</div>`
        );
      } else if (f.freq_key || f.color_home_key || f.color_away_key) {
        consumed.add(f.key);
        if (f.color_home_key) consumed.add(f.color_home_key);
        if (f.color_away_key) consumed.add(f.color_away_key);
        if (f.freq_key) consumed.add(f.freq_key);
        pairedHtml.push(
          `<div class="acc-paired-row">` +
          renderAccessoryControlHtml(f) +
          renderAccessoryControlHtml(f.color_home_key ? fmap[f.color_home_key] : null) +
          renderAccessoryControlHtml(f.color_away_key ? fmap[f.color_away_key] : null) +
          renderAccessoryControlHtml(f.freq_key ? fmap[f.freq_key] : null) +
          `</div>`
        );
      }
    });

    gFields.forEach(f => {
      if (!consumed.has(f.key)) miscFields.push(f);
    });
    const miscHtml = miscFields.length
      ? `<div class="acc-misc-grid">${miscFields.map(renderAccessoryControlHtml).join("")}</div>`
      : "";

    return `
      <div class="card">
        <h2>${grp.title}</h2>
        ${pairedHtml.join("")}
        ${miscHtml}
      </div>
    `;
  }).join("");
}

function onAccessoryFieldChange(key) {
  accDirty = true;
  const f = getAccFieldMap()[key];
  if (f && f.freq_key) {
    const srcEl = document.getElementById("acc_" + key);
    const freqEl = document.getElementById("acc_" + f.freq_key);
    if (srcEl && freqEl && Number(srcEl.value) > 0 && Number(freqEl.value) === 4) {
      freqEl.value = "0";
    }
  }
}

async function loadAccessoriesSchema() {
  try {
    const r = await fetch("/api/accessories/schema");
    accSchema = await r.json();
    renderAccessoriesUi();
    await loadAccessoriesState(true);
  } catch (e) {
    const container = document.getElementById("accGroupsContainer");
    if (container) container.innerHTML = '<div class="card">Failed to load accessories schema.</div>';
  }
}

async function loadAccessoriesState(silent = false) {
  try {
    const r = await fetch("/api/accessories/state");
    const d = await r.json();
    if (!d.ok) return;
    const chk = document.getElementById("chkAccAutoApply");
    if (chk && d.auto_apply !== undefined) chk.checked = !!d.auto_apply;
    const vals = d.values || {};
    if (accSchema && Array.isArray(accSchema.fields)) {
      accSchema.fields.forEach(f => {
        const el = document.getElementById("acc_" + f.key);
        if (!el) return;
        if (Object.prototype.hasOwnProperty.call(vals, f.key)) {
          el.value = String(vals[f.key]);
        } else if (!accDirty) {
          el.value = "0";
        }
      });
    }
    accDirty = false;
    if (!silent) {
      showToast(d.live_valid ? `Reloaded live accessories (${d.pd_count || 1} PlayerData)` : "Loaded saved offline accessories");
    }
  } catch (e) {}
}

function collectAccessoryValuesFromForm() {
  const out = {};
  if (!accSchema || !Array.isArray(accSchema.fields)) return out;
  accSchema.fields.forEach(f => {
    const el = document.getElementById("acc_" + f.key);
    if (!el) return;
    let n = parseInt(el.value, 10);
    if (Number.isNaN(n)) n = 0;
    if (n < f.min_val) n = f.min_val;
    if (n > f.max_val) n = f.max_val;
    out[f.key] = n;
  });
  return out;
}

async function applyAccessories(presetName = "") {
  const values = collectAccessoryValuesFromForm();
  const autoApply = !!(document.getElementById("chkAccAutoApply") || {}).checked;
  showToast("Applying accessories to MyPLAYER...");
  try {
    const r = await fetch("/api/accessories/apply", {
      method: "POST",
      headers: {"Content-Type": "application/json"},
      body: JSON.stringify({ values: values, preset: presetName || "custom", auto_apply: autoApply, backup: true })
    });
    const d = await r.json();
    accDirty = false;
    showToast(d.ok ? (d.message || "Accessories applied") : ("Error: " + (d.error || "apply failed")));
    setTimeout(() => { pollState(); loadAccessoriesState(true); }, 500);
  } catch (e) {
    showToast("Apply failed: " + e);
  }
}

function loadAccessoryPresetIntoForm(presetId) {
  const p = ((accSchema && accSchema.presets) || []).find(x => x.id === presetId);
  if (!p) return;
  Object.entries(p.values || {}).forEach(([k, v]) => {
    const el = document.getElementById("acc_" + k);
    if (el) el.value = String(v);
  });
  accDirty = true;
  showToast(`Loaded '${p.name}' into form — adjust or click Apply Accessories`);
}

async function applyAccessoryPreset(presetId) {
  loadAccessoryPresetIntoForm(presetId);
  const autoApply = !!(document.getElementById("chkAccAutoApply") || {}).checked;
  showToast(`Applying preset '${presetId}'...`);
  try {
    const r = await fetch("/api/accessories/apply", {
      method: "POST",
      headers: {"Content-Type": "application/json"},
      body: JSON.stringify({ preset_id: presetId, auto_apply: autoApply, backup: true })
    });
    const d = await r.json();
    accDirty = false;
    showToast(d.ok ? (d.message || "Preset applied") : ("Error: " + (d.error || "apply failed")));
    setTimeout(() => { pollState(); loadAccessoriesState(true); }, 500);
  } catch (e) {
    showToast("Apply preset failed: " + e);
  }
}

function mirrorLeftToRight() {
  const bases = ["ARM", "ELBOW", "WRIST", "FINGERS", "LEG", "KNEE", "ANKLE"];
  const suffixes = ["", "_HOME_COLOR", "_AWAY_COLOR", "_FREQUENCY"];
  let copied = 0;
  bases.forEach(b => {
    suffixes.forEach(suf => {
      const lEl = document.getElementById("acc_LEFT_" + b + suf);
      const rEl = document.getElementById("acc_RIGHT_" + b + suf);
      if (lEl && rEl) {
        rEl.value = lEl.value;
        copied++;
      }
    });
  });
  accDirty = true;
  showToast(`Mirrored Left gear & colors to Right (${copied} fields) \u2014 click Apply Accessories`);
}

function setEquippedAlways() {
  if (!accSchema || !Array.isArray(accSchema.fields)) return;
  let updated = 0;
  accSchema.fields.forEach(f => {
    if (!f.freq_key) return;
    const itemEl = document.getElementById("acc_" + f.key);
    const freqEl = document.getElementById("acc_" + f.freq_key);
    if (itemEl && freqEl && Number(itemEl.value) > 0) {
      freqEl.value = "0";
      updated++;
    }
  });
  accDirty = true;
  showToast(`Set ${updated} equipped item frequency to Always \u2014 click Apply Accessories`);
}

async function refreshAccessoriesLive() {
  accDirty = false;
  try {
    const r = await fetch("/api/accessories/refresh", { method: "POST", headers: {"Content-Type": "application/json"}, body: "{}" });
    const d = await r.json();
    showToast(d.message || "Refreshing accessories...");
    setTimeout(() => { pollState(); loadAccessoriesState(false); }, 500);
  } catch (e) {
    showToast("Refresh failed: " + e);
  }
}

async function clearAllAccessories() {
  try {
    const r = await fetch("/api/accessories/reset", {
      method: "POST",
      headers: {"Content-Type": "application/json"},
      body: JSON.stringify({ backup: true })
    });
    const d = await r.json();
    accDirty = false;
    showToast(d.ok ? (d.message || "Cleared body accessories") : ("Error: " + (d.error || "reset failed")));
    setTimeout(() => { pollState(); loadAccessoriesState(true); }, 500);
  } catch (e) {
    showToast("Clear failed: " + e);
  }
}
</script>
</body>
</html>
"""


class StudioHandler(BaseHTTPRequestHandler):
    def log_message(self, fmt: str, *args: Any) -> None:
        return

    def _bridge_dir(self) -> Path:
        return Path(getattr(self.server, "bridge_dir", BRIDGE_DIR))

    def _read_json_body(self) -> dict[str, Any]:
        length = int(self.headers.get("Content-Length", "0"))
        if length <= 0:
            return {}
        body = self.rfile.read(length)
        payload = json.loads(body.decode("utf-8"))
        if not isinstance(payload, dict):
            raise ValueError("JSON body must be an object")
        return payload

    def _send_json(self, code: int, obj: Any) -> None:
        raw = json.dumps(obj).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)

    def _send_text(self, code: int, ctype: str, text: str) -> None:
        raw = text.encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", f"{ctype}; charset=utf-8")
        self.send_header("Content-Length", str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)

    def do_GET(self) -> None:
        parsed = urlparse(self.path)
        path = parsed.path
        query = parse_qs(parsed.query, keep_blank_values=True)
        bdir = self._bridge_dir()
        if path == "/":
            self._send_text(HTTPStatus.OK, "text/html", HTML_PAGE)
            return
        if path == "/api/state":
            self._send_json(HTTPStatus.OK, collect_state())
            return
        if path == "/api/scenes":
            if SCENES_PATH.exists():
                self._send_text(
                    HTTPStatus.OK,
                    "application/json",
                    SCENES_PATH.read_text(encoding="utf-8"),
                )
            else:
                self._send_json(HTTPStatus.OK, {"scenes": [], "career_events": []})
            return
        if path == "/api/log":
            self._send_text(HTTPStatus.OK, "text/plain", read_log_tail(80))
            return
        if path == "/api/accessories/schema":
            self._send_json(HTTPStatus.OK, ac.get_schema_payload())
            return
        if path == "/api/wardrobe/state":
            wstate_path = bdir / "wardrobe_state.json"
            state_data = read_json_safe(bdir / "state.json") or {}
            wardrobe_meta = state_data.get("wardrobe", {}) if isinstance(state_data, dict) else {}
            st = collect_state() if bdir == BRIDGE_DIR else {"bridge_alive": False}
            bridge_alive = bool(st.get("bridge_alive")) if bdir == BRIDGE_DIR else bool(wardrobe_meta.get("sigs_ok"))
            data = read_json_safe(wstate_path)
            if isinstance(data, dict) and isinstance(data.get("closets"), dict):
                self._send_json(
                    HTTPStatus.OK,
                    {
                        "ok": True,
                        "bridge_alive": bridge_alive,
                        "wardrobe": wardrobe_meta,
                        "shoes": data.get("shoes", {}),
                        "closets": data.get("closets", {}),
                    },
                )
            else:
                self._send_json(
                    HTTPStatus.OK,
                    {
                        "ok": True,
                        "bridge_alive": bridge_alive,
                        "wardrobe": wardrobe_meta,
                        "shoes": {},
                        "closets": {},
                    },
                )
            return
        if path == "/api/wardrobe/catalog":
            cat_path = bdir / "wardrobe_catalog.json"
            data = read_json_safe(cat_path)
            items = data.get("items", []) if isinstance(data, dict) and isinstance(data.get("items"), list) else []
            q = (query.get("q", [""])[0] or "").strip()
            slot = (query.get("slot", ["all"])[0] or "all").strip()
            try:
                limit = int((query.get("limit", ["120"])[0] or "120").strip())
            except ValueError:
                limit = 120
            try:
                offset = int((query.get("offset", ["0"])[0] or "0").strip())
            except ValueError:
                offset = 0
            filtered = ac.filter_wardrobe_items(items, query=q, slot=slot, offset=offset, limit=limit)
            self._send_json(HTTPStatus.OK, {"ok": True, **filtered})
            return
        if path == "/api/accessories/state":
            acc_state_path = bdir / "accessories_state.json"
            acc_persist_path = bdir / "offline_accessories.txt"
            st = collect_state()
            bridge_alive = bool(st.get("bridge_alive")) and (bdir == BRIDGE_DIR)
            data = read_json_safe(acc_state_path)
            use_json = isinstance(data, dict) and isinstance(data.get("values"), dict)
            if use_json and not bridge_alive and acc_persist_path.exists():
                try:
                    if acc_persist_path.stat().st_mtime > acc_state_path.stat().st_mtime:
                        use_json = False
                except OSError:
                    pass
            if use_json:
                self._send_json(
                    HTTPStatus.OK,
                    {
                        "ok": True,
                        "bridge_alive": bridge_alive,
                        "live_valid": bool(data.get("live_valid", False)) and bridge_alive,
                        "pd_count": int(data.get("pd_count", 0)) if bridge_alive else 0,
                        "auto_apply": bool(data.get("auto_apply", True)),
                        "active_preset": str(data.get("active_preset", "")),
                        "values": data.get("values", {}),
                    },
                )
            else:
                preset, auto_apply, vals = ac.parse_accessories_file(acc_persist_path)
                self._send_json(
                    HTTPStatus.OK,
                    {
                        "ok": True,
                        "bridge_alive": bridge_alive,
                        "live_valid": False,
                        "pd_count": 0,
                        "auto_apply": auto_apply,
                        "active_preset": preset,
                        "values": vals,
                    },
                )
            return
        if path == "/api/tattoos/presets":
            style = (query.get("style", [""])[0] or "").strip()
            search = (query.get("search", [""])[0] or "").strip().lower()
            presets = tp.list_tattoo_presets(style=style or None)
            if search:
                presets = [
                    p
                    for p in presets
                    if search
                    in " ".join([
                        str(p.get("id", "")),
                        str(p.get("name", "")),
                        str(p.get("subtitle", "")),
                        str(p.get("style", "")),
                        *p.get("highlights", ()),
                    ]).lower()
                ]
            zones_meta = [
                {
                    "id": zid,
                    "name": zname,
                    "defaults": {
                        "x": tp.ZONE_DEFAULTS[zid][0],
                        "y": tp.ZONE_DEFAULTS[zid][1],
                        "scale": tp.ZONE_DEFAULTS[zid][2],
                    },
                }
                for zid, zname in tp.ZONE_NAMES.items()
            ]
            self._send_json(
                HTTPStatus.OK,
                {
                    "ok": True,
                    "presets": presets,
                    "scopes": tp.TATTOO_PRESET_SCOPES,
                    "color_styles": tp.list_tattoo_color_styles(),
                    "catalog": tp.list_art_catalog(),
                    "zones": zones_meta,
                },
            )
            return
        if path == "/api/tattoos/slots":
            slots_path = bdir / "tattoos_slots.json"
            persist_path = bdir / "offline_tattoos.txt"
            data = read_json_safe(slots_path)
            use_json = isinstance(data, dict) and isinstance(data.get("slots"), list)
            if use_json and persist_path.exists():
                try:
                    if persist_path.stat().st_mtime > slots_path.stat().st_mtime:
                        use_json = False
                except OSError:
                    pass
            if use_json:
                raw_slots = data["slots"]
                enriched = [enrich_tattoo_slot_row(s, idx=i) for i, s in enumerate(raw_slots)]
                self._send_json(
                    HTTPStatus.OK,
                    {
                        "ok": True,
                        "count": len(enriched),
                        "max_slots": int(data.get("max_slots", tp.MAX_TATTOO_SLOTS)),
                        "active_preset": str(data.get("active_preset", "")),
                        "active_scope": str(data.get("active_scope", "")),
                        "rts_ready": bool(data.get("rts_ready", False)),
                        "slots": enriched,
                    },
                )
            else:
                preset, scope, raw_slots = parse_offline_tattoos_file(persist_path)
                enriched = [enrich_tattoo_slot_row(s, idx=i) for i, s in enumerate(raw_slots)]
                self._send_json(
                    HTTPStatus.OK,
                    {
                        "ok": True,
                        "count": len(enriched),
                        "max_slots": tp.MAX_TATTOO_SLOTS,
                        "active_preset": preset,
                        "active_scope": scope,
                        "rts_ready": False,
                        "slots": enriched,
                    },
                )
            return
        self._send_json(HTTPStatus.NOT_FOUND, {"error": "not found"})

    def _queue_cmd_with_bdir(self, bdir: Path, payload: dict[str, Any]) -> int:
        with _CMD_LOCK:
            seq = next_cmd_seq()
            cmd = dict(payload)
            cmd["seq"] = seq
            write_json_atomic(bdir / "cmd.json", cmd)
            return seq

    def do_POST(self) -> None:
        path = self.path.split("?", 1)[0]
        bdir = self._bridge_dir()
        if path == "/api/command":
            try:
                payload = self._read_json_body()
                if "action" not in payload:
                    self._send_json(HTTPStatus.BAD_REQUEST, {"ok": False, "error": "missing action"})
                    return
                with _CMD_LOCK:
                    seq = next_cmd_seq()
                    cmd = dict(payload)
                    cmd["seq"] = seq
                    write_json_atomic(bdir / "cmd.json", cmd)
                    st = collect_state()
                    apply_offline_cfg_if_needed(payload, bool(st.get("bridge_alive")))
                msg = (
                    f"Command '{payload['action']}' (seq={seq}) queued"
                    + ("" if st.get("bridge_alive") else " & saved to bridge_config.json")
                )
                self._send_json(HTTPStatus.OK, {"ok": True, "seq": seq, "message": msg})
            except Exception as exc:
                self._send_json(HTTPStatus.INTERNAL_SERVER_ERROR, {"ok": False, "error": str(exc)})
            return

        if path == "/api/accessories/apply":
            try:
                payload = self._read_json_body()
                if "values" in payload and isinstance(payload["values"], dict):
                    values = ac.validate_accessory_values(payload["values"])
                    preset_id = str(payload.get("preset", payload.get("preset_id", ""))).strip()
                elif "preset_id" in payload:
                    preset_id = str(payload.get("preset_id", "")).strip()
                    values = ac.get_preset_values(preset_id)
                else:
                    raise ValueError("Missing accessory values or preset_id")
                auto_apply = bool(payload.get("auto_apply", True))
                do_backup = bool(payload.get("backup", True))
                backup_ok, backup_msg = (
                    run_save_backup() if (do_backup and bdir == BRIDGE_DIR) else (True, "skipped")
                )

                cmd_text = ac.format_accessories_file(
                    values, preset=preset_id, auto_apply=auto_apply
                )
                write_text_atomic(bdir / "accessories_cmd.txt", cmd_text)

                st = collect_state()
                bridge_alive = bool(st.get("bridge_alive")) and (bdir == BRIDGE_DIR)
                if bridge_alive:
                    seq = self._queue_cmd_with_bdir(bdir, {"action": "accessories_apply"})
                    msg = f"Queued {len(values)} accessory field(s) to live bridge (seq={seq})"
                else:
                    write_offline_accessories_and_state(bdir, values, preset_id, auto_apply)
                    msg = f"Saved {len(values)} accessory field(s) to offline_accessories.txt"

                self._send_json(
                    HTTPStatus.OK,
                    {
                        "ok": True,
                        "preset": preset_id,
                        "fields_applied": len(values),
                        "auto_apply": auto_apply,
                        "bridge_alive": bridge_alive,
                        "backup_ok": backup_ok,
                        "backup_message": backup_msg,
                        "message": msg,
                    },
                )
            except ValueError as exc:
                self._send_json(HTTPStatus.BAD_REQUEST, {"ok": False, "error": str(exc)})
            except Exception as exc:
                self._send_json(HTTPStatus.INTERNAL_SERVER_ERROR, {"ok": False, "error": str(exc)})
            return

        if path == "/api/accessories/reset":
            try:
                payload = self._read_json_body()
                do_backup = bool(payload.get("backup", True))
                backup_ok, backup_msg = (
                    run_save_backup() if (do_backup and bdir == BRIDGE_DIR) else (True, "skipped")
                )
                st = collect_state()
                bridge_alive = bool(st.get("bridge_alive")) and (bdir == BRIDGE_DIR)
                if bridge_alive:
                    seq = self._queue_cmd_with_bdir(bdir, {"action": "accessories_clear"})
                    msg = f"Queued accessories_clear (seq={seq})"
                else:
                    persist_path = bdir / "offline_accessories.txt"
                    _, auto_apply, existing = ac.parse_accessories_file(persist_path)
                    merged = dict(existing)
                    for k in ac.CLEARABLE_ACCESSORY_KEYS:
                        merged[k] = 0
                    write_offline_accessories_and_state(bdir, merged, "clean_minimal", auto_apply)
                    msg = "Cleared body accessory fields in offline_accessories.txt"
                self._send_json(
                    HTTPStatus.OK,
                    {
                        "ok": True,
                        "bridge_alive": bridge_alive,
                        "backup_ok": backup_ok,
                        "backup_message": backup_msg,
                        "message": msg,
                    },
                )
            except Exception as exc:
                self._send_json(HTTPStatus.INTERNAL_SERVER_ERROR, {"ok": False, "error": str(exc)})
            return

        if path == "/api/accessories/refresh":
            try:
                st = collect_state()
                bridge_alive = bool(st.get("bridge_alive")) and (bdir == BRIDGE_DIR)
                if bridge_alive:
                    seq = self._queue_cmd_with_bdir(bdir, {"action": "accessories_refresh"})
                    msg = f"Queued live accessories reload (seq={seq})"
                else:
                    msg = "Game is not running; displaying offline_accessories.txt"
                self._send_json(HTTPStatus.OK, {"ok": True, "bridge_alive": bridge_alive, "message": msg})
            except Exception as exc:
                self._send_json(HTTPStatus.INTERNAL_SERVER_ERROR, {"ok": False, "error": str(exc)})
            return

        if path == "/api/wardrobe/unlock":
            try:
                st = collect_state()
                bridge_alive = bool(st.get("bridge_alive")) and (bdir == BRIDGE_DIR)
                if bridge_alive or bdir != BRIDGE_DIR:
                    seq = self._queue_cmd_with_bdir(bdir, {"action": "wardrobe_unlock"})
                    msg = f"Queued native wardrobe unlock + catalog export (seq={seq})"
                else:
                    msg = "NBA 2K22 is not running — native wardrobe auto-unlocks once MyCAREER loads"
                self._send_json(HTTPStatus.OK, {"ok": True, "bridge_alive": bridge_alive, "message": msg})
            except Exception as exc:
                self._send_json(HTTPStatus.INTERNAL_SERVER_ERROR, {"ok": False, "error": str(exc)})
            return

        if path == "/api/wardrobe/refresh":
            try:
                st = collect_state()
                bridge_alive = bool(st.get("bridge_alive")) and (bdir == BRIDGE_DIR)
                if bridge_alive or bdir != BRIDGE_DIR:
                    seq = self._queue_cmd_with_bdir(bdir, {"action": "wardrobe_refresh"})
                    msg = f"Queued wardrobe state refresh (seq={seq})"
                else:
                    msg = "NBA 2K22 is not running; showing last saved wardrobe_state.json"
                self._send_json(HTTPStatus.OK, {"ok": True, "bridge_alive": bridge_alive, "message": msg})
            except Exception as exc:
                self._send_json(HTTPStatus.INTERNAL_SERVER_ERROR, {"ok": False, "error": str(exc)})
            return

        if path == "/api/wardrobe/equip":
            try:
                payload = self._read_json_body()
                crc = ac.parse_hex_u32(payload.get("crc"), field_name="crc")
                closet = ac.validate_closet_index(payload.get("closet", -1))
                write_text_atomic(bdir / "wardrobe_cmd.txt", ac.format_wardrobe_cmd_file(crc=crc, closet=closet))
                st = collect_state()
                bridge_alive = bool(st.get("bridge_alive")) and (bdir == BRIDGE_DIR)
                if bridge_alive or bdir != BRIDGE_DIR:
                    seq = self._queue_cmd_with_bdir(bdir, {"action": "wardrobe_equip"})
                    msg = f"Queued equip 0x{crc:08X} into {ac.CLOSET_LABELS.get(closet, closet)} (seq={seq})"
                else:
                    self._send_json(
                        HTTPStatus.BAD_REQUEST,
                        {"ok": False, "error": "Launch NBA 2K22 and load a MyCAREER save to equip into live EquipData"},
                    )
                    return
                self._send_json(
                    HTTPStatus.OK,
                    {"ok": True, "crc": f"0x{crc:08X}", "closet": closet, "bridge_alive": bridge_alive, "message": msg},
                )
            except ValueError as exc:
                self._send_json(HTTPStatus.BAD_REQUEST, {"ok": False, "error": str(exc)})
            except Exception as exc:
                self._send_json(HTTPStatus.INTERNAL_SERVER_ERROR, {"ok": False, "error": str(exc)})
            return

        if path == "/api/wardrobe/unequip":
            try:
                payload = self._read_json_body()
                slot_crc = ac.parse_hex_u32(payload.get("slot_crc"), field_name="slot_crc")
                closet = ac.validate_closet_index(payload.get("closet", -1))
                write_text_atomic(
                    bdir / "wardrobe_cmd.txt",
                    ac.format_wardrobe_cmd_file(slot_crc=slot_crc, closet=closet),
                )
                st = collect_state()
                bridge_alive = bool(st.get("bridge_alive")) and (bdir == BRIDGE_DIR)
                if bridge_alive or bdir != BRIDGE_DIR:
                    seq = self._queue_cmd_with_bdir(bdir, {"action": "wardrobe_unequip"})
                    msg = f"Queued unequip slot 0x{slot_crc:08X} from {ac.CLOSET_LABELS.get(closet, closet)} (seq={seq})"
                else:
                    self._send_json(
                        HTTPStatus.BAD_REQUEST,
                        {"ok": False, "error": "Launch NBA 2K22 and load a MyCAREER save to unequip live slots"},
                    )
                    return
                self._send_json(
                    HTTPStatus.OK,
                    {"ok": True, "slot_crc": f"0x{slot_crc:08X}", "closet": closet, "bridge_alive": bridge_alive, "message": msg},
                )
            except ValueError as exc:
                self._send_json(HTTPStatus.BAD_REQUEST, {"ok": False, "error": str(exc)})
            except Exception as exc:
                self._send_json(HTTPStatus.INTERNAL_SERVER_ERROR, {"ok": False, "error": str(exc)})
            return

        if path == "/api/tattoos/presets/apply":
            try:
                payload = self._read_json_body()
                preset_id = str(payload.get("preset_id", "")).strip()
                scope = str(payload.get("scope", "upper_body")).strip()
                color_style = payload.get("color_style", None)
                do_backup = bool(payload.get("backup", True))
                backup_ok, backup_msg = (run_save_backup() if do_backup else (True, "skipped"))

                preset = tp.get_tattoo_preset(preset_id, scope=scope, color_style=color_style)
                resolved_scope = preset["scope"]
                if resolved_scope == "full_body":
                    replace = True
                elif "replace" in payload:
                    replace = bool(payload["replace"])
                else:
                    replace = bool(preset["default_replace"])

                pack_text = tp.format_tattoo_pack_file(
                    preset["tattoos"],
                    preset["id"],
                    scope=resolved_scope,
                    replace=replace,
                    default_style=preset["color_style"],
                )
                write_text_atomic(bdir / "tattoo_pack_cmd.txt", pack_text)

                st = collect_state()
                bridge_alive = bool(st.get("bridge_alive")) and (bdir == BRIDGE_DIR)
                if bridge_alive:
                    seq = self._queue_cmd_with_bdir(
                        bdir,
                        {
                            "action": "tattoo_apply_pack",
                            "preset": preset["id"],
                            "scope": resolved_scope,
                            "replace": 1 if replace else 0,
                        },
                    )
                    msg = f"Applied {preset['name']} ({preset['scope_label']}, {preset['color_style_label']}, {preset['slot_count']} slots) to live bridge (seq={seq})"
                else:
                    persist_path = bdir / "offline_tattoos.txt"
                    if replace:
                        merged = list(preset["tattoos"])
                    else:
                        _, _, existing = parse_offline_tattoos_file(persist_path)
                        if len(existing) + len(preset["tattoos"]) > tp.MAX_TATTOO_SLOTS:
                            self._send_json(
                                HTTPStatus.BAD_REQUEST,
                                {
                                    "ok": False,
                                    "error": f"Not enough free slots (have {len(existing)}, adding {len(preset['tattoos'])}, max {tp.MAX_TATTOO_SLOTS})",
                                },
                            )
                            return
                        merged = existing + list(preset["tattoos"])
                    write_offline_tattoos_and_slots(bdir, merged, preset["id"], resolved_scope)
                    msg = f"Saved {preset['name']} ({preset['scope_label']}, {preset['color_style_label']}, {len(merged)}/100 slots) to offline_tattoos.txt"

                self._send_json(
                    HTTPStatus.OK,
                    {
                        "ok": True,
                        "preset_id": preset["id"],
                        "scope": resolved_scope,
                        "color_style": preset["color_style"],
                        "color_style_label": preset["color_style_label"],
                        "slots_applied": preset["slot_count"],
                        "replace": replace,
                        "bridge_alive": bridge_alive,
                        "backup_ok": backup_ok,
                        "backup_message": backup_msg,
                        "message": msg,
                    },
                )
            except ValueError as exc:
                self._send_json(HTTPStatus.BAD_REQUEST, {"ok": False, "error": str(exc)})
            except Exception as exc:
                self._send_json(HTTPStatus.INTERNAL_SERVER_ERROR, {"ok": False, "error": str(exc)})
            return

        if path == "/api/tattoos/clear":
            try:
                _ = self._read_json_body()
                st = collect_state()
                bridge_alive = bool(st.get("bridge_alive")) and (bdir == BRIDGE_DIR)
                if bridge_alive:
                    seq = self._queue_cmd_with_bdir(bdir, {"action": "tattoo_clear"})
                    msg = f"Queued tattoo_clear (seq={seq})"
                else:
                    write_offline_tattoos_and_slots(bdir, [], "", "")
                    msg = "Cleared all tattoos in offline_tattoos.txt"
                self._send_json(HTTPStatus.OK, {"ok": True, "bridge_alive": bridge_alive, "message": msg})
            except Exception as exc:
                self._send_json(HTTPStatus.INTERNAL_SERVER_ERROR, {"ok": False, "error": str(exc)})
            return

        if path == "/api/tattoos/inject":
            try:
                payload = self._read_json_body()
                tid = int(payload.get("tattoo_id", 0))
                if not (1 <= tid <= tp.TATTOO_MAX_ID):
                    raise ValueError(f"tattoo_id must be 1..{tp.TATTOO_MAX_ID}")
                zid = tp.resolve_tattoo_zone(payload.get("zone", 0))
                style = tp.resolve_tattoo_color_style(payload.get("style", 0), default=0)
                style_label = tp.TATTOO_COLOR_STYLES[style][1]
                def_x, def_y, def_scale = tp.ZONE_DEFAULTS[zid]
                x = float(payload.get("x", def_x))
                y = float(payload.get("y", def_y))
                scale = float(payload.get("scale", def_scale))
                rot = float(payload.get("rotation", 0.0)) % 360.0
                if not (math.isfinite(x) and -1.0 <= x <= 1.0):
                    raise ValueError("x must be within [-1.0, 1.0]")
                if not (math.isfinite(y) and -1.0 <= y <= 1.0):
                    raise ValueError("y must be within [-1.0, 1.0]")
                if not (math.isfinite(scale) and tp.MIN_SCALE <= scale <= tp.MAX_SCALE):
                    raise ValueError(f"scale must be within [{tp.MIN_SCALE}, {tp.MAX_SCALE}]")
                slot_idx = int(payload.get("slot", -1))

                st = collect_state()
                bridge_alive = bool(st.get("bridge_alive")) and (bdir == BRIDGE_DIR)
                if bridge_alive:
                    seq = self._queue_cmd_with_bdir(
                        bdir,
                        {
                            "action": "tattoo_inject",
                            "zone": zid,
                            "tattoo_id": tid,
                            "style": style,
                            "x": x,
                            "y": y,
                            "scale": scale,
                            "rotation": rot,
                            "slot": slot_idx,
                        },
                    )
                    msg = f"Queued tattoo #{tid} ({style_label}) in {tp.ZONE_NAMES[zid]} (seq={seq})"
                else:
                    persist_path = bdir / "offline_tattoos.txt"
                    preset, scope, existing = parse_offline_tattoos_file(persist_path)
                    entry = {
                        "zone": zid,
                        "id": tid,
                        "style": style,
                        "x": x,
                        "y": y,
                        "sx": scale,
                        "sy": scale,
                        "rot": rot,
                    }
                    if 0 <= slot_idx < len(existing):
                        existing[slot_idx] = entry
                        target_slot = slot_idx
                    else:
                        if len(existing) >= tp.MAX_TATTOO_SLOTS:
                            self._send_json(HTTPStatus.BAD_REQUEST, {"ok": False, "error": "All 100 tattoo slots are full"})
                            return
                        target_slot = len(existing)
                        existing.append(entry)
                    write_offline_tattoos_and_slots(bdir, existing, preset, scope)
                    msg = f"Saved tattoo #{tid} ({style_label}) in {tp.ZONE_NAMES[zid]} at offline slot {target_slot}"
                self._send_json(HTTPStatus.OK, {"ok": True, "bridge_alive": bridge_alive, "message": msg})
            except ValueError as exc:
                self._send_json(HTTPStatus.BAD_REQUEST, {"ok": False, "error": str(exc)})
            except Exception as exc:
                self._send_json(HTTPStatus.INTERNAL_SERVER_ERROR, {"ok": False, "error": str(exc)})
            return

        if path == "/api/tattoos/remove":
            try:
                payload = self._read_json_body()
                if "slot" not in payload:
                    raise ValueError("Missing slot index")
                slot_idx = int(payload["slot"])
                if slot_idx < 0 or slot_idx >= tp.MAX_TATTOO_SLOTS:
                    raise ValueError(f"slot must be 0..{tp.MAX_TATTOO_SLOTS - 1}")
                st = collect_state()
                bridge_alive = bool(st.get("bridge_alive")) and (bdir == BRIDGE_DIR)
                if bridge_alive:
                    seq = self._queue_cmd_with_bdir(bdir, {"action": "tattoo_remove", "slot": slot_idx})
                    msg = f"Queued removal of slot {slot_idx} (seq={seq})"
                else:
                    persist_path = bdir / "offline_tattoos.txt"
                    preset, scope, existing = parse_offline_tattoos_file(persist_path)
                    if slot_idx >= len(existing):
                        raise ValueError(f"Invalid slot {slot_idx} (active count={len(existing)})")
                    existing.pop(slot_idx)
                    write_offline_tattoos_and_slots(bdir, existing, preset, scope)
                    msg = f"Removed offline tattoo slot {slot_idx}"
                self._send_json(HTTPStatus.OK, {"ok": True, "bridge_alive": bridge_alive, "message": msg})
            except ValueError as exc:
                self._send_json(HTTPStatus.BAD_REQUEST, {"ok": False, "error": str(exc)})
            except Exception as exc:
                self._send_json(HTTPStatus.INTERNAL_SERVER_ERROR, {"ok": False, "error": str(exc)})
            return

        if path == "/api/backup":
            if not BACKUP_SCRIPT.exists():
                self._send_json(HTTPStatus.NOT_FOUND, {"ok": False, "error": "backup_saves.sh not found"})
                return
            try:
                ok, out = run_save_backup()
                self._send_json(HTTPStatus.OK if ok else HTTPStatus.INTERNAL_SERVER_ERROR, {"ok": ok, "output": out, "error": "" if ok else out})
            except Exception as exc:
                self._send_json(HTTPStatus.INTERNAL_SERVER_ERROR, {"ok": False, "error": str(exc)})
            return

        self._send_json(HTTPStatus.NOT_FOUND, {"error": "not found"})


def main() -> None:
    parser = argparse.ArgumentParser(description="NBA 2K22 macOS Web Control Panel")
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=22022)
    args = parser.parse_args()

    BRIDGE_DIR.mkdir(parents=True, exist_ok=True)
    if not CFG_PATH.exists():
        write_json_atomic(CFG_PATH, DEFAULT_CFG)
    init_seq_counter()

    server = ThreadingHTTPServer((args.host, args.port), StudioHandler)
    print(f"NBA 2K22 Studio running at http://{args.host}:{args.port}", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
