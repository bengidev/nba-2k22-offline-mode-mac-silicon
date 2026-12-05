# Desain Implementasi NBA 2K22 — Opsi 2 (CrossOver Preview 27.0) + Offline Cutscene Bridge + Currency/Attribute/Badge/Cosmetic Studio

**Tanggal:** 2026-12-05  
**Workspace / Game:** `~/Library/Application Support/CrossOver/Bottles/<BottleName>/drive_c/Games/<NBA2K22Dir>/NBA 2K22`  
**Environment:** macOS Apple Silicon, CrossOver Preview `27.0.0.41303`, Bottle `Windows 10 Bottle` (`win64`, shared bottle dengan game lain).

---

## 1. Tujuan & Persetujuan Desain

1. **Menyediakan Opsi 2 (Ekosistem Looyh)** yang diadaptasi agar berjalan mulus di mesin macOS + CrossOver Preview 27.0 tanpa merusak game lain di bottle bersama (`Windows 10 Bottle`):
   - `NBA 2K22 Hook` (`v0.0.16`) + folder `mods/` + overlay `F8`.
   - `Plugin Script Pack` (`v1.0`: `Player Editor+`, dll.).
   - `NBA 2K22 Tools` (`v1.0.1`) jalur peluncuran satu wineserver, disertai **Web Control Panel lokal macOS** (nol WPF, tidak mewajibkan instalasi `.NET 4.8` pada bottle bersama).
   - Struktur siap-pakai `nlsc_drop/` + installer otomatis `scripts/install_nlsc_mods.sh` dengan deteksi tabrakan `dinput8.dll` vs `d3d11.dll`.
2. **Menghubungkan MyCAREER Offline ke Cutscene (`CAREEROFFLINE` mode `4` -> Cutscene Engine):**
   - Semua 19.903 aset story/cutscene (`0C`, `2S` voiceover `.wav`, `2Q` level 3D) ada di disk dan `CAREERMODE_STORYDATA` tetap dialokasikan di mode `4`.
   - Masalah terjadi karena >50 gerbang `GameMode_GetMode() == 3` pada `dir_story.vcc`, `StorySceneEnvironment`, `Director2`, dan `CareerTimeline` menolak mode `4`.
   - Solusi: hook `GameMode_GetMode()` (`0x140ede630`) yang **return-address-scoped** sehingga HANYA 4 subsistem cutscene melihat mode `3`, sementara save/load lokal dan sisa game tetap di mode `4`. Ditambah kontrol flag `IsPreludeOver` dan pemicu manual StoryScene (`1..3707`).
   - **Batasan jujur:** Cutscene lokal (`dir_story` / `StorySceneEnvironment` / `Director2` / `CareerTimeline`: pre-game entry, tunnel, on-court, press conference, endorsement/milestone, prelude/draft lokal) berjalan offline; cutscene quest NPC area *Cancha Del Mar* yang meminta `CAREERMODE_QUEST_MANAGER::DATA::SendQuestServerRequest` (`0x1403f6290`) tidak terpicu organik tanpa server 2K, namun scene 3D-nya tetap dapat dipicu via StoryScene Trigger.
3. **Memaksimalkan Currency, Upgrades Atribut, Badge Upgrade Points & Kosmetik/Tato:**
   - **Offline MyCAREER SP** (untuk upgrade atribut di MyCAREER Offline): `*(uint64_t*)0x14632b478 + 0x469b58` (dari `CareerMode_GetCurrency()` `0x1411c4730`).
   - **Online VC / MT / Tokens:** `int64_t[3]` pada `0x14648db08`.
   - **Badge Upgrade Points:** `CAREERMODE_DATA + 0x17958` (`earned_badge_pts[9]` di `+0x17a64`, `extra_badge_pts[9]` di `+0x17a9c`) beserta bitfield pool pada `USERDATA_MYPLAYER + 0x2822c` (bits `1..8`, menjaga invarian `earned >= extra` dan `sum(extra) <= pool` agar tidak memicu assert di `0x1411c4624` dan `0x1411da33d`).
   - **Kosmetik, Sepatu, Aksesoris & Tato:** Bypass `USERDATA_MYPLAYER::ValidateClothes` (`0x140be4750`), tambah CRC purchased ke `CAREERMODE_DATA + 0x924`, bersinergi dengan `Player Editor+` (`F8`) & `NBA 2K22 Tools`.

---

## 2. Arsitektur & Keselamatan

- **NBA2K22.exe TIDAK diubah di disk** (SHA-256 baseline disimpan untuk verifikasi).
- **Proxy DLL `NBA 2K22/dinput8.dll`** (dikompilasi lokal via `x86_64-w64-mingw32-gcc`):
  - Memverifikasi byte signature fungsi sebelum patch runtime.
  - Berkomunikasi dengan Web Studio via JSON atomik di `NBA 2K22/nba2k22_bridge/{cmd.json,state.json,bridge_config.json,bridge.log}`.
  - Mendukung DLL chaining ke `looyh_dinput8.dll` bila versi Looyh Hook memakai `dinput8.dll`, atau hidup berdampingan jika memakai `d3d11.dll`.
- **Isolasi Bottle Bersama (`Windows 10 Bottle`):**
  - `user.reg` hanya diubah pada section `[Software\\Wine\\AppDefaults\\NBA2K22.exe\\DllOverrides]`.
  - Switcher backend per-sesi (`--backend dxmt|dxvk|d3dmetal`) memakai `bin/wine --env CX_GRAPHICS_BACKEND=...` tanpa menyentuh `cxbottle.conf`.
  - Auto-backup `Steam settings / save`, `VideoSettings.cfg`, dan `NBA2K22.ini` sebelum peluncuran.
