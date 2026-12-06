# NBA 2K22 Setup Guide — Option 2 (CrossOver Preview 27.0) + Offline Cutscene Bridge

This setup integrates the **Option 2 ecosystem (Looyh Hook + Plugin Script Pack + NBA 2K22 Tools)** with the **Companion Proxy DLL (`NBA 2K22/dinput8.dll`)** and a **macOS Web Studio (Zero-WPF)** so every core mod feature works smoothly offline on macOS:

1. **MyCAREER Offline Cutscene Bridge** — Connects `CAREEROFFLINE` mode (`4`) to the cutscene engine (`dir_story.vcc`, `StorySceneEnvironment`, `Director2`, `CareerTimeline`) using return-address-scoped hooks while keeping local save storage intact.
2. **Currency, Attributes & Badge Persistence** — Live control of Offline SP (MyCAREER Offline upgrades), global VC/MT/Tokens, and **Badge Upgrade Points** (`extra_pool` + `MarkUserDataDirty`), plus an offline `ProcessLevelChanges` (`0x141212da0`) hook and `NBA 2K22/nba2k22_bridge/offline_badges.txt` auto-restore so equipped badges persist after matches and game restarts.
3. **Cosmetics, Shoes, Accessories & Tattoos** — Runtime bypass of `ValidateClothes` (`0x140be4750`), CRC injection into `CAREERMODE_PURCHASED_DATA`, plus `mods/` asset loading and `Player Editor+` (`F8`).
4. **Shared Bottle Isolation (`Windows 10 Bottle`)** — DLL overrides apply strictly under `[Software\Wine\AppDefaults\NBA2K22.exe\DllOverrides]`, and the per-session graphics backend flag (`dxmt` / `dxvk` / `d3dmetal`) leaves global bottle settings untouched.
5. **Offline VC Store & Cart Purchase Bypass** — Hooks `CartUpdateState` (`0x1413ecf40`), `ClearAllAnimOwned` (`0x141178330`), and `ResetUserInventoryVector` (`0x1405a0a90`) for offline VC Cart checkouts (Animations/Jump Shots/Post Fades, Boosts, Attributes, and Clothing/Shoes/Accessories/Tattoos) with local persistence in `NBA 2K22/nba2k22_bridge/offline_animations.txt` and `NBA 2K22/nba2k22_bridge/offline_inventory.txt` across menu resets and restarts.
6. **Live 3D Tattoo Preset Pack & Studio** — Hooks `DefaultProvider` (`GetRT` / `GetNextTattoo`) and `Compositor_UseLiveSlots` (`0x140354560`) with native GPU render-target allocation (`CreateTattooRTs`) and `USERDATA_MYPLAYER` mirror persistence (`NBA 2K22/nba2k22_bridge/offline_tattoos.txt`) so full tattoo packs apply live in 3D via the Web Studio **Tattoo Studio** tab without online Tattoo Parlor servers.
7. **Offline Practice 96% Stall Fix & `TK_WORLD` Diagnostics** — Hooks `GetArenaNetMode` (`0x14167af00`), `TkWorld_ActivateMenu` (`0x1417020f0`), `PreludeLanding_GoToPractice` (`0x1405c17c0`), and `Story_GoToPractice` (`0x140a4ac90` / vtable slot `0x142581cd8`) to force offline arena mode and lock `TEAM_PRACTICE_FACILITY` (`arena_id = 8`) routing on Practice transitions, plus `GetContentSeasonNumber` (`0x14041f620`) to clamp offline/post-live seasons (`> 7`) to Season `1` (preventing `ACTIVITY2_ARENA` / `WORLD_SESSION::IsLoadFinished` stalls on missing `_s08`–`_s10` level files) and `WS_IsLoadFinished` (`0x1416a17c0`) for live `m_state == 7` / `tkworld` gate telemetry written to `state.json` and `bridge.log`.
8. **Offline Neighborhood Guard & Native MyPLAYER Wardrobe** — Blocks online-only Neighborhood routing (`arena_id = 1 / 17`, `story_event = 0x0f`) in `TkWorld_ActivateMenu`, heals `CAREERMODE_DATA.story_event` back to `0x1e` to prevent MyCAREER save lockouts while keeping Offline Team Practice working, flips wearable `ONLINE_STORE_ITEM` owned bits in-place, exports `wardrobe_catalog.json` on the worker thread, and equips/unequips directly into `USERDATA_MYPLAYER + 0x118` (`MYPLAYER_EQUIP_DATA`) synced with `CAREERMODE_DATA` alongside 79-field `PLAYERDATA` on-court accessory bitfields.

---

## Daily Usage

```bash
# Default launch (DXMT + Auto Save Backup + Web Studio at http://127.0.0.1:22022)
./scripts/launch_nba2k22.sh

# If the F8 Looyh Hook overlay renders blank or crashes under DXMT, try DXVK or D3DMetal:
./scripts/launch_nba2k22.sh --backend dxvk
./scripts/launch_nba2k22.sh --backend d3dmetal
```

Open **http://127.0.0.1:22022** in your macOS browser to manage SP, VC, Badge Points, the Cutscene Bridge, `IsPreludeOver`, the 3,707-Scene StoryScene Browser, the **Accessories & Gear** tab (Native Wardrobe + 79-field `PLAYERDATA` accessories), the **Tattoo Studio** preset packs, `ValidateClothes`, and the Offline VC Store / Cart Purchase Bypass toggle in real time.

---

## Installing NLSC Community Mod Files (Option 2)

- **Core components:**
  - **NBA 2K22 Hook v0.0.16** (`NBA 2K22/looyh_dinput8.dll` + `NBA 2K22/NBA2K_Hook.dll` + `NBA 2K22/NBA2K_Hook/`) — automatically chained by our Companion Bridge `NBA 2K22/dinput8.dll`.
  - **Plugin Script Pack (`Scripts.zip`)** (`NBA 2K22/NBA2K_Hook/Scripts/`: `FreeCamera.lua`, `PlayerEditor+/`, `RosterModding.lua`, `UnlockDebugOptions.lua`).
  - **NBA 2K22 Tools v1.0.1** (`tools/NBA2K22_Tools/NBA2K22 Tools.exe`) — **Native Win32 C++** (does not require `.NET Framework 4.8` / WPF).
- **Optional downloads in `nlsc_drop/`:**
  - Community cyberfaces, shoes, tattoos, rosters, courts, and jerseys from NLSC Downloads (`https://forums.nba-live.com/downloads.php?cat=251`), plus CLI helpers `./scripts/fetch_nlsc_chrome.mjs` and `./scripts/sync_nlsc_content_mods.mjs` to inspect and download non-CAPTCHA files via local Google Chrome.

To install archives or folders dropped into `nlsc_drop/`, run:

```bash
./scripts/install_nlsc_mods.sh --dry-run   # Preview file destinations first
./scripts/install_nlsc_mods.sh             # Install + protect against dinput8/d3d11 collisions
```

The installer detects Hook, Script/Plugin, and Tool archives or extracted directories (including direct payload extraction from `Setup .exe` installers without launching a GUI):
- If `d3d11.dll` is present: it is placed side-by-side and `AppDefaults\NBA2K22.exe` automatically adds `"d3d11"="native,builtin"`.
- If `dinput8.dll` is used by the Hook: the Hook DLL is saved as `NBA 2K22/looyh_dinput8.dll`, and our Bridge `dinput8.dll` automatically loads it and verifies `NBA2K_Hook.dll`.

To launch `NBA 2K22 Tools.exe` inside the same CrossOver wineserver:
```bash
./scripts/launch_tools.sh
```

---

## Honest Offline Cutscene Notes & Limitations

- **Works offline:** Pre-game Entry, SuperTunnel, On-Court Story, Press Conferences, Milestone/Endorsement cutscenes, and local Prelude/Draft progression triggered by `dir_story`, `StorySceneEnvironment`, `Director2`, and `CareerTimeline`.
- **Does not trigger organically without 2K servers:** Online NPC questlines in the *Cancha Del Mar* area that rely on server mission queries (`SendQuestServerRequest`). All 3,707 scene assets are still present on disk and can be manually triggered through the **Cutscene Studio** tab in the Web Control Panel.

---

## Renaming MyPLAYER / MyCAREER Saves

Exit **NBA 2K22** completely before modifying save files so the running game does not overwrite your edits on shutdown. Preview changes safely with `--dry-run` first, then run without `--dry-run` to update your encrypted save and config files:

```bash
# Dry-run verification (no disk writes):
python3 scripts/rename_myplayer.py --old-first "OldFirst" --old-last "OldLast" --first "NewFirst" --last "NewLast" --dry-run

# Live update (automatically backs up saves before writing):
python3 scripts/rename_myplayer.py --old-first "OldFirst" --old-last "OldLast" --first "NewFirst" --last "NewLast"
```

---

## Backup & Recovery

- Initial backups of `user.reg`, `cxbottle.conf`, `VideoSettings.cfg`, `NBA2K22.ini`, and the `NBA2K22.exe` SHA-256 checksum are stored in `backups/config/initial/`.
- To restore `user.reg` & `VideoSettings.cfg` to their pre-mod state:
  ```bash
  python3 scripts/configure_crossover.py --restore
  ```
