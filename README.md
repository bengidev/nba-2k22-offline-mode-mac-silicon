# NBA 2K22 Offline Mode & Cutscene Bridge — macOS Apple Silicon (CrossOver Preview)

A complete toolchain for running **NBA 2K22** offline on **macOS Apple Silicon** (**CrossOver Preview 27.0+ / DXMT**) with full MyCAREER Offline Cutscene support, live SP/VC/Badge control, cosmetic validation bypass, a Zero-WPF macOS Web Studio, and isolated NLSC community mod automation.

> **Content & Licensing Notice:** This repository contains only the companion proxy DLL source code, automation scripts, Web Studio, extracted scene catalog, and documentation. Copyrighted game assets (`NBA 2K22/`), third-party NLSC binaries and archives (`NBA2K_Hook`, `NBA2K22 Tools`, `.iff` packs under `nlsc_drop/` or `tools/`), and personal bottle registries/saves (`backups/`) are strictly excluded via [`.gitignore`](./.gitignore).

---

## Key Features

1. **Companion Proxy DLL ([`bridge_src/`](./bridge_src) → `NBA 2K22/dinput8.dll`)**
   - **MyCAREER Offline Cutscene Bridge:** Uses a return-address-scoped hook on `GameMode_GetMode()` (`0x140ede630`) so only the cutscene subsystems (`dir_story.vcc`, `StorySceneEnvironment`, `Director2`, `CareerTimeline`) see mode `3` (*MyCAREER*), while local save persistence and the rest of the engine stay safely in mode `4` (*CAREEROFFLINE*).
   - **Currency, Attribute & Badge Persistence:** Direct live control over Offline SP, global VC/MT/Tokens (`0x14648db08`), and Badge Upgrade Points (enforcing `extra_pool` + `MarkUserDataDirty`), paired with a trampoline hook on `CAREERMODE_PROGRESSION::BADGES::ProcessLevelChanges` (`0x141212da0`) so in-game *Badge Upgrades* changes commit locally to `CAREERMODE_DATA + 0x17a00` + `PLAYERDATA` and auto-restore from `NBA 2K22/nba2k22_bridge/offline_badges.txt` across post-game `SyncProgToPD` (`0x141210390`) syncs and restarts.
   - **Cosmetics, Shoes, Accessories & Tattoos:** Runtime bypass of `ValidateClothes` (`0x140be4750`) and CRC injection into `CAREERMODE_PURCHASED_DATA`.
   - **Offline VC Store & Cart Purchase Bypass:** Hooks `CartUpdateState` (`0x1413ecf40`) so VC Cart checkouts succeed offline without 2K servers (supporting Animations/Jump Shots, Boosts, Attributes, and Clothing/Shoes/Accessories/Tattoos), paired with `ClearAllAnimOwned` (`0x141178330`) and `ResetUserInventoryVector` (`0x1405a0a90`) hooks + local persistence in `NBA 2K22/nba2k22_bridge/offline_animations.txt` and `NBA 2K22/nba2k22_bridge/offline_inventory.txt` so purchased animations and gear remain visible and equippable across *My Animations* / *MyPLAYER Appearance* resets and restarts.
   - **Live 3D Tattoo Preset Pack & Compositor Hooks:** Hooks `DefaultProvider` (`GetRT` / `GetNextTattoo`) and `Compositor_UseLiveSlots` (`0x140354560`) with native GPU render-target allocation (`CreateTattooRTs`) and `USERDATA_MYPLAYER` mirror persistence (`NBA 2K22/nba2k22_bridge/offline_tattoos.txt`) so full tattoo packs render live in 3D without online Tattoo Parlor servers.
   - **Offline Practice 96% Stall Fix & `TK_WORLD` Diagnostics:** Hooks `GetArenaNetMode` (`0x14167af00`), `TkWorld_ActivateMenu` (`0x1417020f0`), `PreludeLanding_GoToPractice` (`0x1405c17c0`), and `Story_GoToPractice` (`0x140a4ac90` via vtable slot `0x142581cd8`) to force offline arena mode and lock `TEAM_PRACTICE_FACILITY` (`arena_id = 8`) routing on Practice transitions, plus `GetContentSeasonNumber` (`0x14041f620`) to clamp offline/post-live seasons (`> 7`) to Season `1` (preventing `ACTIVITY2_ARENA` / `WORLD_SESSION::IsLoadFinished` stalls on missing `_s08`–`_s10` level files) and `WS_IsLoadFinished` (`0x1416a17c0`) for live `m_state == 7` / `tkworld` gate telemetry in `state.json` and `bridge.log`.
   - **Offline Neighborhood Guard & Save Lockout Prevention:** Intercepts online-only Neighborhood routes (`arena_id = 1 / 17`, `story_event = 0x0f`) in `TkWorld_ActivateMenu`, heals `CAREERMODE_DATA.story_event` back to `0x1e`, and safely returns to the Offline MyCAREER Hub (`0x354c1bb2`) while keeping Offline Team Practice (`arena_id = 8`) working.
   - **Native MyPLAYER Appearance Wardrobe & On-Court Accessories:** Flips wearable `ONLINE_STORE_ITEM` owned flags safely in-place (zero memory-pool bloat), exports a searchable `wardrobe_catalog.json` on the background worker thread, and equips/unequips directly into `USERDATA_MYPLAYER + 0x118` (`MYPLAYER_EQUIP_DATA`) synced with `CAREERMODE_DATA` and persisted in `offline_inventory.txt`, paired with 79-field `PLAYERDATA` on-court accessory bitfields.
   - **Looyh Hook Chaining:** Automatically chains to `looyh_dinput8.dll` and verifies `NBA2K_Hook.dll` without DLL collisions.

2. **Zero-WPF macOS Web Studio ([`studio/nba2k22_studio.py`](./studio/nba2k22_studio.py))**
   - Local web control panel at `http://127.0.0.1:22022` that eliminates any need to install `.NET Framework 4.8` / WPF into a shared Wine bottle.
   - Bundles the **3,707-entry StoryScene** catalog ([`studio/scenes_catalog.json`](./studio/scenes_catalog.json) & [`studio/extract_scenes.py`](./studio/extract_scenes.py)) and live environment/mod inspection.
   - Provides the live `Store Cart Hook` status pill, live `Saved Store CRCs` / `Saved Anim CRCs` counters, and `Enable Offline VC Store & Cart Purchase Bypass` toggle.
   - Includes the **Accessories & Gear** tab ([`studio/accessories_catalog.py`](./studio/accessories_catalog.py), [`tests/test_accessories.py`](./tests/test_accessories.py)) for Native Wardrobe closet management + 79-field `PLAYERDATA` on-court accessory bitfields, and the **Tattoo Studio** tab and preset catalog ([`studio/tattoo_presets.py`](./studio/tattoo_presets.py)) for one-click themed tattoo packs and custom slot editing, backed by unit tests in [`tests/test_tattoo_presets.py`](./tests/test_tattoo_presets.py).

3. **Shared-Bottle Isolation & CrossOver Launchers ([`scripts/`](./scripts))**
   - [`scripts/configure_crossover.py`](./scripts/configure_crossover.py): Scopes `DllOverrides` strictly to `[Software\Wine\AppDefaults\NBA2K22.exe\DllOverrides]` and sets `WINDOWMODE=1` (Borderless Windowed) without touching other games in the same bottle.
   - [`scripts/launch_nba2k22.sh`](./scripts/launch_nba2k22.sh): Automatically backs up saves ([`scripts/backup_saves.sh`](./scripts/backup_saves.sh)), starts the Web Studio, and launches NBA 2K22 with per-session graphics backend selection (`dxmt` / `dxvk` / `d3dmetal`).
   - [`scripts/launch_tools.sh`](./scripts/launch_tools.sh): Launches `NBA 2K22 Tools` inside the same CrossOver bottle and wineserver.
   - [`scripts/rename_myplayer.py`](./scripts/rename_myplayer.py): Bit-exact MyPLAYER Build & MyCAREER save renamer that dynamically reads Blowfish and CRC32 constants from `NBA2K22.exe`, performs full in-memory round-trip verification before writing, creates an automatic save backup, and refuses live writes while `NBA2K22.exe` is running.

4. **Safe NLSC Mod Sync & Installation ([`scripts/`](./scripts))**
   - [`scripts/fetch_nlsc_chrome.mjs`](./scripts/fetch_nlsc_chrome.mjs) & [`scripts/install_nlsc_mods.sh`](./scripts/install_nlsc_mods.sh): Downloads and installs `NBA2K22_Hook`, `Scripts.zip`, and `NBA2K22 Tools` via local Google Chrome CDP (strictly skipping any CAPTCHA/login gates).
   - [`scripts/sync_nlsc_content_mods.mjs`](./scripts/sync_nlsc_content_mods.mjs) & [`scripts/install_content_mods.py`](./scripts/install_content_mods.py): Optional utilities to sync safe NLSC content categories (`Shoes`, `FrontendArt`, `GameArt`, `Jerseys`, `Courts`), extract `.iff` assets into isolated `NBA 2K22/mods/<Pack>/` folders, detect file overlaps across packs, and generate `nlsc_mods_report.md`.

---

## Prerequisites & Quickstart

### macOS Prerequisites
- **CrossOver Preview** (`27.0+`, Windows 10 64-bit bottle)
- **mingw-w64** (`x86_64-w64-mingw32-gcc`, e.g., `brew install mingw-w64`)
- **Python 3.10+** & **Node.js 20+**
- **Archive extractors** (for NLSC mods): `/usr/bin/unzip`, `7zz` (`brew install sevenzip`), and CrossOver's bundled `unrar`
- **Google Chrome** (optional, for automated NLSC Chrome CDP downloads)

### Setup Steps
1. Place the contents of this repository in your NBA 2K22 workspace directory (alongside the `NBA 2K22/` game folder).
2. Build the Companion Proxy DLL (`NBA 2K22/dinput8.dll`):
   ```bash
   cd bridge_src && make
   ```
3. *(Optional)* Download and install the Looyh Hook / Tools / Script Pack ecosystem or NLSC content packs:
   ```bash
   node scripts/fetch_nlsc_chrome.mjs
   bash scripts/install_nlsc_mods.sh

   # Optional content mod sync (Shoes, Frontend Art, Game Art, Jerseys, Courts):
   node scripts/sync_nlsc_content_mods.mjs --cats 257,259,258,255,256
   python3 scripts/install_content_mods.py
   ```
4. Launch the game and Web Control Panel:
   ```bash
   ./scripts/launch_nba2k22.sh
   ```
   Open **http://127.0.0.1:22022** in your macOS browser, and press **`F8`** in-game for the **NBA2K_Hook** overlay.

### Environment Overrides
Scripts target the `Windows 10 Bottle` directory under `~/Library/Application Support/CrossOver/Bottles/` by default. Override these variables or pass a backend flag if your setup differs:
```bash
export CROSSOVER_BOTTLE="Your Bottle Name"
# or specify the full bottle path:
export CROSSOVER_BOTTLE_DIR="/path/to/bottle"

# Per-session graphics backend:
./scripts/launch_nba2k22.sh --backend dxmt      # default
./scripts/launch_nba2k22.sh --backend dxvk
./scripts/launch_nba2k22.sh --backend d3dmetal
```

---

## Additional Documentation
- Operational setup & troubleshooting guide: [`README_MOD_SETUP.md`](./README_MOD_SETUP.md)
- Technical design & offline bridge memory offsets: [`docs/superpowers/specs/2026-12-05-nba2k22-opsi2-crossover-cutscenes-design.md`](./docs/superpowers/specs/2026-12-05-nba2k22-opsi2-crossover-cutscenes-design.md)
