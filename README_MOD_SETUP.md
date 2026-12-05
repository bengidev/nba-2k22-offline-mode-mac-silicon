# Panduan Setup NBA 2K22 — Opsi 2 (CrossOver Preview 27.0) + Offline Cutscene Bridge

Setup ini mengintegrasikan ekosistem **Opsi 2 (Looyh Hook + Plugin Script Pack + NBA 2K22 Tools)** dengan **Companion Proxy DLL (`NBA 2K22/dinput8.dll`)** dan **Web Studio macOS (Zero-WPF)** agar seluruh fitur berikut berjalan offline dan mulus di macOS:

1. **MyCAREER Offline Cutscene Bridge** — Menghubungkan mode `CAREEROFFLINE` (`4`) ke subsistem cutscene (`dir_story.vcc`, `StorySceneEnvironment`, `Director2`, `CareerTimeline`) menggunakan hook terbatas *return-address*, menjaga save lokal tetap aman.
2. **Currency, Atribut & Badge Points** — Mengatur Offline SP (atribut MyCAREER Offline), VC/MT/Tokens global, serta **Badge Upgrade Points** (aman terhadap batas `extra_pool`).
3. **Kosmetik, Sepatu, Aksesoris & Tato** — Bypass `ValidateClothes` (`0x140be4750`), inject `CAREERMODE_PURCHASED_DATA`, plus folder `mods/` & `Player Editor+` (`F8`).
4. **Isolasi Bottle Bersama (`Windows 10 Bottle`)** — Override DLL hanya dipasang pada `[Software\Wine\AppDefaults\NBA2K22.exe\DllOverrides]` dan switcher grafis (`dxmt` / `dxvk` / `d3dmetal`) berjalan per-sesi tanpa mengubah setting global bottle.

---

## Cara Menjalankan Harian

```bash
# Mode default (DXMT + Auto Backup Save + Web Studio di http://127.0.0.1:22022)
./scripts/launch_nba2k22.sh

# Jika overlay F8 milik Looyh Hook blank atau crash di DXMT, coba DXVK atau D3DMetal:
./scripts/launch_nba2k22.sh --backend dxvk
./scripts/launch_nba2k22.sh --backend d3dmetal
```

Buka browser macOS ke **http://127.0.0.1:22022** untuk mengontrol SP, VC, Badge Points, Cutscene Bridge, IsPreludeOver, Browser 3.707 StoryScene, dan ValidateClothes secara live.

---

## Status & Cara Memasang File Komunitas NLSC (Opsi 2)

- **Sudah terpasang:**
  - **NBA 2K22 Hook v0.0.16** (`NBA 2K22/looyh_dinput8.dll` + `NBA 2K22/NBA2K_Hook.dll` + `NBA 2K22/NBA2K_Hook/`) — otomatis di-chain oleh Companion Bridge `NBA 2K22/dinput8.dll`.
  - **Plugin Script Pack (`Scripts.zip`)** (`NBA 2K22/NBA2K_Hook/Scripts/`: `FreeCamera.lua`, `PlayerEditor+/`, `RosterModding.lua`, `UnlockDebugOptions.lua`).
  - **NBA 2K22 Tools v1.0.1** (`tools/NBA2K22_Tools/NBA2K22 Tools.exe`) — terverifikasi **Native Win32 C++** (tidak membutuhkan `.NET Framework 4.8` / WPF!).
- **Opsional tambahan di `nlsc_drop/`:**
  - Mod *cyberface / shoes / tattoos / rosters / courts / jerseys* dari kategori Download NLSC (`https://forums.nba-live.com/downloads.php?cat=251`), serta alat bantu CLI `./scripts/fetch_nlsc_chrome.mjs` untuk mengecek & mengunduh file bebas CAPTCHA via Chrome lokal.

Untuk menambah arsip/folder baru yang Anda drop ke `nlsc_drop/`, jalankan:

```bash
./scripts/install_nlsc_mods.sh --dry-run   # Cek tujuan file terlebih dahulu
./scripts/install_nlsc_mods.sh             # Pasang + otomatis jaga kolisi dinput8/d3d11
```

Skrip ini otomatis mendeteksi arsip maupun folder ter-ekstrak untuk Hook, Scripts/Plugins, dan Tools (termasuk ekstraksi langsung payload `Setup .exe` tanpa GUI):
- Bila memakai `d3d11.dll`: ditempatkan berdampingan dan `AppDefaults\NBA2K22.exe` otomatis menambahkan `"d3d11"="native,builtin"`.
- Bila memakai `dinput8.dll`: Hook disimpan sebagai `NBA 2K22/looyh_dinput8.dll` dan Bridge `dinput8.dll` kita akan me-load Hook serta memverifikasi `NBA2K_Hook.dll` secara otomatis.

Untuk menjalankan `NBA 2K22 Tools.exe` pada wineserver yang sama:
```bash
./scripts/launch_tools.sh
```

---

## Catatan & Batasan Jujur Cutscene Offline

- **Berjalan offline:** Cutscene Pre-Game Entry, SuperTunnel, On-Court Story, Press Conference, Milestone/Endorsement, serta alur Prelude/Draft lokal yang dipicu oleh `dir_story`, `StorySceneEnvironment`, `Director2`, dan `CareerTimeline`.
- **Tidak terpicu otomatis tanpa server 2K:** Questline NPC online di area *Cancha Del Mar* yang meminta status misi dari server 2K (`SendQuestServerRequest`). Namun seluruh 3.707 aset scene tetap ada di disk dan dapat dipicu secara manual lewat tab **Cutscene Studio** di Web Control Panel.

---

## Pemulihan & Keamanan

- Backup awal `user.reg`, `cxbottle.conf`, `VideoSettings.cfg`, `NBA2K22.ini`, dan SHA-256 `NBA2K22.exe` tersimpan di `backups/config/initial/`.
- Untuk memulihkan `user.reg` & `VideoSettings.cfg` ke kondisi awal sebelum modifikasi:
  ```bash
  python3 scripts/configure_crossover.py --restore
  ```
