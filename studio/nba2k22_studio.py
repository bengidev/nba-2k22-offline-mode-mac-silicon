#!/usr/bin/env python3
"""macOS Web Control Panel (Zero-WPF) for NBA 2K22 Option 2 + Offline Cutscene Bridge."""

from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import threading
import time
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any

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
        cfg["freeze_sp_val"] = 9999999
        cfg["freeze_vc_val"] = 9999999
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
  </div>
</header>

<nav class="tabs">
  <button class="active" data-tab="tabDash">1. Dashboard & Quick Max</button>
  <button data-tab="tabCurrency">2. Currency, Attributes & Badges</button>
  <button data-tab="tabCutscenes">3. Cutscene Studio (Offline)</button>
  <button data-tab="tabCosmetics">4. Cosmetics, Shoes & Tattoos</button>
  <button data-tab="tabMods">5. Mod Manager & NLSC Setup</button>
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
        </div>
        <p id="lastStatusText" class="hint" style="margin-top:10px;">Last status: -</p>
      </div>

      <div class="card">
        <h2>Quick Actions & Save Safety</h2>
        <p class="hint">Maximize attribute SP, VC, MT, Tokens, Badge Upgrade Points (while a MyCAREER save is loaded), and enable the Cutscene Bridge plus ValidateClothes bypass in 1 click.</p>
        <div class="row">
          <button class="btn primary" onclick="sendCmd({action:'max_all'})">Max All</button>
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
      <h2>Badge Upgrade Points (MyCAREER)</h2>
      <p class="hint">Updates <code>earned_badge_pts</code> (+0x17a64) &amp; <code>extra_badge_pts</code> (+0x17a9c) while syncing the 8-bit <code>USERDATA_MYPLAYER+0x2822c</code> pool to preserve game invariants (<code>earned &gt;= extra</code> &amp; <code>sum(extra) &lt;= pool</code>). Note: requires an active MyCAREER save.</p>
      <div class="row">
        <label class="field">Finishing <input id="inB0" type="number" min="0" max="200" value="60" /></label>
        <label class="field">Shooting <input id="inB1" type="number" min="0" max="200" value="60" /></label>
        <label class="field">Playmaking <input id="inB2" type="number" min="0" max="200" value="60" /></label>
        <label class="field">Defense/Reb <input id="inB3" type="number" min="0" max="200" value="60" /></label>
        <label class="field">Extra / Cat (0..60) <input id="inBExtra" type="number" min="0" max="60" value="40" /></label>
      </div>
      <div class="row">
        <button class="btn primary" onclick="applyBadges()">Apply Badge Points</button>
        <button class="btn secondary" onclick="maxBadges()">Max Default (60 / Extra 40)</button>
        <label class="toggle"><input id="chkAutoBadges" type="checkbox" onchange="saveConfig()" /> Keep at Max during MyCAREER session</label>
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

  <!-- TAB 4 -->
  <section id="tabCosmetics" class="tab-pane">
    <div class="grid">
      <div class="card">
        <h2>Offline Clothing &amp; Shoe Validation Bypass</h2>
        <p class="hint">Disables <code>USERDATA_MYPLAYER::ValidateClothes</code> (<code>0x140be4750</code>) so the game does not reset unpurchased or modded shoes, accessories, jerseys, or tattoos lacking an online 2K inventory record.</p>
        <label class="toggle">
          <input id="chkBypassClothes" type="checkbox" onchange="saveConfig()" />
          <strong>Enable ValidateClothes Bypass</strong>
        </label>
        <p id="clothesStatus" class="hint" style="margin-top:8px;">Runtime patch status: -</p>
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
        <li><span>1. <strong>Player Editor+ (Looyh Plugin Script Pack)</strong></span><span>Open in-game with <code>F8</code> → edit headbands, arm/leg sleeves, compression gear, and custom shoes freely</span></li>
        <li><span>2. <strong>NBA 2K22 Tools (External, same wineserver)</strong></span><span>Use Player Appearance / Accessories / Tattoos / Shoes tabs to assign full 3D models &amp; IDs</span></li>
        <li><span>3. <strong>Folder <code>NBA 2K22/mods/</code> (Looyh Hook)</strong></span><span>Place custom shoes, HD tattoos, and cyberface/jersey IFF packs without altering base <code>0A..3N</code> archives</span></li>
      </ul>
    </div>
  </section>

  <!-- TAB 5 -->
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
let editingInputs = new Set();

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

function saveConfig() {
  sendCmd({
    action: "set_config",
    cutscene_bridge: document.getElementById("chkCutsceneBridge").checked ? 1 : 0,
    bypass_validate_clothes: document.getElementById("chkBypassClothes").checked ? 1 : 0,
    freeze_sp: document.getElementById("chkFreezeSP").checked ? 1 : 0,
    freeze_sp_val: +val("inSP") || 9999999,
    freeze_vc: document.getElementById("chkFreezeVC").checked ? 1 : 0,
    freeze_vc_val: +val("inVC") || 9999999,
    auto_max_badges: document.getElementById("chkAutoBadges").checked ? 1 : 0,
    offline_store_purchase: document.getElementById("chkOfflineStore").checked ? 1 : 0
  });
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

function maxBadges() {
  setVal("inB0", 60); setVal("inB1", 60); setVal("inB2", 60); setVal("inB3", 60); setVal("inBExtra", 40);
  applyBadges();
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

    document.getElementById("chkCutsceneBridge").checked = !!cfg.cutscene_bridge;
    document.getElementById("chkBypassClothes").checked = !!cfg.bypass_validate_clothes;
    document.getElementById("chkFreezeSP").checked = !!cfg.freeze_sp;
    document.getElementById("chkFreezeVC").checked = !!cfg.freeze_vc;
    document.getElementById("chkAutoBadges").checked = !!cfg.auto_max_badges;
    document.getElementById("chkOfflineStore").checked = (cfg.offline_store_purchase === undefined) ? true : !!cfg.offline_store_purchase;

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
      document.getElementById("statBadges").textContent = bg.earned.join(" / ");
      document.getElementById("badgeLiveInfo").textContent =
        `Live Badge Earned: [${bg.earned.join(", ")}] | Extra: [${bg.extra.join(", ")}] | Extra Pool: ${bg.extra_pool}`;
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

loadScenes();
pollState();
refreshLog();
setInterval(pollState, 1200);
setInterval(refreshLog, 3000);
</script>
</body>
</html>
"""


class StudioHandler(BaseHTTPRequestHandler):
    def log_message(self, fmt: str, *args: Any) -> None:
        return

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
        path = self.path.split("?", 1)[0]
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
        self._send_json(HTTPStatus.NOT_FOUND, {"error": "not found"})

    def do_POST(self) -> None:
        path = self.path.split("?", 1)[0]
        if path == "/api/command":
            try:
                length = int(self.headers.get("Content-Length", "0"))
                body = self.rfile.read(length) if length > 0 else b"{}"
                payload = json.loads(body.decode("utf-8"))
                if not isinstance(payload, dict) or "action" not in payload:
                    self._send_json(HTTPStatus.BAD_REQUEST, {"ok": False, "error": "missing action"})
                    return
                with _CMD_LOCK:
                    seq = next_cmd_seq()
                    cmd = dict(payload)
                    cmd["seq"] = seq
                    write_json_atomic(CMD_PATH, cmd)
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

        if path == "/api/backup":
            if not BACKUP_SCRIPT.exists():
                self._send_json(HTTPStatus.NOT_FOUND, {"ok": False, "error": "backup_saves.sh not found"})
                return
            try:
                proc = subprocess.run(
                    ["/bin/bash", str(BACKUP_SCRIPT)],
                    cwd=str(WORKSPACE),
                    capture_output=True,
                    text=True,
                    timeout=30,
                )
                ok = proc.returncode == 0
                out = (proc.stdout or proc.stderr or "").strip()
                self._send_json(HTTPStatus.OK if ok else HTTPStatus.INTERNAL_SERVER_ERROR, {"ok": ok, "output": out, "error": proc.stderr.strip()})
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
