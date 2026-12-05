#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WORKSPACE="$(cd "${SCRIPT_DIR}/.." && pwd)"
DROP_DIR="${WORKSPACE}/nlsc_drop"
GAME_DIR="${WORKSPACE}/NBA 2K22"
TOOLS_DIR="${WORKSPACE}/tools/NBA2K22_Tools"
CONFIGURE_PY="${SCRIPT_DIR}/configure_crossover.py"
CX_WINE="/Applications/CrossOver Preview.app/Contents/SharedSupport/CrossOver/bin/wine"
BOTTLE_NAME="${CROSSOVER_BOTTLE:-Windows 10 Bottle}"

DRY_RUN=0
ARG_DIR=""
for arg in "$@"; do
  case "$arg" in
    --dry-run)
      DRY_RUN=1
      ;;
    -h|--help)
      echo "Pemakaian: $0 [--dry-run] [folder_sumber]"
      exit 0
      ;;
    *)
      ARG_DIR="$arg"
      ;;
  esac
done

if [[ -n "${ARG_DIR}" ]]; then
  DROP_DIR="${ARG_DIR}"
fi

python3 - "${DROP_DIR}" "${GAME_DIR}" "${TOOLS_DIR}" "${DRY_RUN}" "${CX_WINE}" "${BOTTLE_NAME}" "${CONFIGURE_PY}" <<'PYEOF'
import io
import shutil
import struct
import subprocess
import sys
import zipfile
from pathlib import Path

drop_dir = Path(sys.argv[1])
game_dir = Path(sys.argv[2])
tools_dir = Path(sys.argv[3])
dry_run = bool(int(sys.argv[4]))
cx_wine = sys.argv[5]
bottle_name = sys.argv[6]
configure_py = sys.argv[7]

IGNORE_NAMES = {".ds_store", "thumbs.db", "__macosx"}

if not drop_dir.exists():
    print(f"Folder drop tidak ditemukan: {drop_dir}")
    sys.exit(1)

items = sorted(p for p in drop_dir.iterdir() if not p.name.startswith(".") and p.name.lower() not in IGNORE_NAMES)
if not items:
    print(f"Folder {drop_dir} masih kosong.")
    sys.exit(0)


def is_ignored(rel: Path) -> bool:
    return any(part.lower() in IGNORE_NAMES or part.startswith("._") for part in rel.parts)


def safe_write_bytes(src_stream, dest_path: Path, label: str) -> None:
    if dry_run:
        print(f"  [DRY-RUN] {label} -> {dest_path}")
        return
    dest_path.parent.mkdir(parents=True, exist_ok=True)
    with dest_path.open("wb") as dst:
        shutil.copyfileobj(src_stream, dst)


def safe_copy_file(src_path: Path, dest_path: Path, label: str) -> None:
    if dry_run:
        print(f"  [DRY-RUN] {label} -> {dest_path}")
        return
    dest_path.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src_path, dest_path)


def normalize_rel(name: str) -> Path | None:
    p = Path(name.replace("\\", "/"))
    if p.is_absolute() or ".." in p.parts:
        return None
    clean_parts = [part for part in p.parts if part not in ("", ".")]
    rel = Path(*clean_parts) if clean_parts else None
    if rel is not None and is_ignored(rel):
        return None
    return rel


def hook_target_path(rel: Path) -> Path:
    parts = list(rel.parts)
    if len(parts) == 1 and parts[0].lower() == "dinput8.dll":
        print("  [COLLISION GUARD] dinput8.dll milik Hook disimpan sebagai looyh_dinput8.dll (Bridge dinput8.dll dipertahankan)")
        return game_dir / "looyh_dinput8.dll"
    if parts[0].lower() == "mods":
        parts[0] = "mods"
    elif parts[0].lower() == "nba2k_hook":
        parts[0] = "NBA2K_Hook"
    return game_dir / Path(*parts)


def extract_embedded_tools_zip(exe_path: Path) -> bytes | None:
    raw = exe_path.read_bytes()
    eocd_positions = []
    pos = 0
    while True:
        k = raw.find(b"PK\x05\x06", pos)
        if k == -1:
            break
        eocd_positions.append(k)
        pos = k + 4

    pk_starts = []
    pos = 0
    while True:
        k = raw.find(b"PK\x03\x04", pos)
        if k == -1:
            break
        pk_starts.append(k)
        pos = k + 4

    for eocd in eocd_positions:
        if eocd + 22 > len(raw):
            continue
        comment_len = struct.unpack_from("<H", raw, eocd + 20)[0]
        end = eocd + 22 + comment_len
        if end > len(raw):
            continue
        cd_offset = struct.unpack_from("<I", raw, eocd + 16)[0]
        cd_size = struct.unpack_from("<I", raw, eocd + 12)[0]
        zip_start = eocd - cd_size - cd_offset
        if 0 <= zip_start < eocd and raw[zip_start : zip_start + 4] == b"PK\x03\x04":
            blob = raw[zip_start:end]
            try:
                with zipfile.ZipFile(io.BytesIO(blob), "r") as zf:
                    names = [n.lower() for n in zf.namelist()]
                    if any(n.endswith("nba2k22 tools.exe") or ("tool" in n and n.endswith(".exe")) for n in names):
                        bad = zf.testzip()
                        if bad is not None:
                            raise zipfile.BadZipFile(f"CRC mismatch on {bad}")
                        return blob
            except Exception:
                continue
    return None


for item in items:
    low = item.name.lower()
    print(f"\n==> Memproses: {item.name} ({'DRY-RUN' if dry_run else 'INSTALL'})")

    # 1. Pre-extracted Hook directory
    if item.is_dir() and "hook" in low:
        files = sorted(p for p in item.rglob("*") if p.is_file())
        basenames = {p.name.lower() for p in files}
        print(f"  Deteksi Hook Folder: d3d11.dll={'d3d11.dll' in basenames}, dinput8.dll={'dinput8.dll' in basenames}, NBA2K_Hook.dll={'nba2k_hook.dll' in basenames}")
        for f in files:
            rel = f.relative_to(item)
            if is_ignored(rel):
                continue
            dest = hook_target_path(rel)
            safe_copy_file(f, dest, str(rel))

    # 2. Pre-extracted Script / Plugin directory
    elif item.is_dir() and ("script" in low or "plugin" in low):
        files = sorted(p for p in item.rglob("*") if p.is_file())
        is_lua_pack = any(f.suffix.lower() == ".lua" for f in files)
        for f in files:
            rel = f.relative_to(item)
            if is_ignored(rel):
                continue
            first = rel.parts[0].lower()
            if first == "nba2k_hook":
                dest = game_dir / "NBA2K_Hook" / Path(*rel.parts[1:])
            elif first in ("plugins", "scripts"):
                cap = "Plugins" if first == "plugins" else "Scripts"
                dest = game_dir / "NBA2K_Hook" / cap / Path(*rel.parts[1:])
            elif is_lua_pack:
                dest = game_dir / "NBA2K_Hook" / "Scripts" / rel
            else:
                dest = game_dir / "NBA2K_Hook" / "Plugins" / rel
            safe_copy_file(f, dest, str(rel))

    # 3. Pre-extracted Tools directory
    elif item.is_dir() and "tool" in low:
        for f in sorted(p for p in item.rglob("*") if p.is_file()):
            rel = f.relative_to(item)
            if not is_ignored(rel):
                safe_copy_file(f, tools_dir / rel, str(rel))

    # 4. Hook .zip archive
    elif item.is_file() and low.endswith(".zip") and "hook" in low:
        with zipfile.ZipFile(item, "r") as zf:
            names = [m.filename.replace("\\", "/") for m in zf.infolist() if not m.is_dir()]
            basenames = {Path(n).name.lower(): n for n in names}
            print(f"  Deteksi Hook ZIP: d3d11.dll={'d3d11.dll' in basenames}, dinput8.dll={'dinput8.dll' in basenames}")

            top_dirs = {normalize_rel(n).parts[0] for n in names if normalize_rel(n)}
            strip_top = None
            if len(top_dirs) == 1:
                only = next(iter(top_dirs))
                if only.lower() not in ("nba2k_hook", "mods"):
                    strip_top = only

            for member in zf.infolist():
                if member.is_dir():
                    continue
                rel = normalize_rel(member.filename)
                if rel is None:
                    continue
                if strip_top and rel.parts[0] == strip_top:
                    if len(rel.parts) == 1:
                        continue
                    rel = Path(*rel.parts[1:])
                dest = hook_target_path(rel)
                with zf.open(member, "r") as src:
                    safe_write_bytes(src, dest, member.filename)

    # 5. Plugin / Script .zip archive
    elif item.is_file() and low.endswith(".zip") and ("script" in low or "plugin" in low):
        with zipfile.ZipFile(item, "r") as zf:
            is_lua_pack = any(m.filename.lower().endswith(".lua") for m in zf.infolist() if not m.is_dir())
            for member in zf.infolist():
                if member.is_dir():
                    continue
                rel = normalize_rel(member.filename)
                if rel is None:
                    continue
                first = rel.parts[0].lower()
                if first == "nba2k_hook":
                    dest = game_dir / "NBA2K_Hook" / Path(*rel.parts[1:])
                elif first in ("plugins", "scripts"):
                    cap = "Plugins" if first == "plugins" else "Scripts"
                    dest = game_dir / "NBA2K_Hook" / cap / Path(*rel.parts[1:])
                elif is_lua_pack:
                    dest = game_dir / "NBA2K_Hook" / "Scripts" / rel
                else:
                    dest = game_dir / "NBA2K_Hook" / "Plugins" / rel
                with zf.open(member, "r") as src:
                    safe_write_bytes(src, dest, member.filename)

    # 6. Tools .zip archive
    elif item.is_file() and "tool" in low and low.endswith(".zip"):
        with zipfile.ZipFile(item, "r") as zf:
            for member in zf.infolist():
                if member.is_dir():
                    continue
                rel = normalize_rel(member.filename)
                if rel is None:
                    continue
                with zf.open(member, "r") as src:
                    safe_write_bytes(src, tools_dir / rel, member.filename)

    # 7. Tools .exe (embedded ZIP extraction first, Wine GUI fallback)
    elif item.is_file() and "tool" in low and low.endswith(".exe"):
        blob = extract_embedded_tools_zip(item)
        if blob is not None:
            print("  Deteksi payload ZIP tertanam di dalam Setup .exe (CRC terverifikasi — ekstraksi langsung tanpa GUI!)")
            with zipfile.ZipFile(io.BytesIO(blob), "r") as zf:
                for member in zf.infolist():
                    if member.is_dir():
                        continue
                    rel = normalize_rel(member.filename)
                    if rel is None:
                        continue
                    with zf.open(member, "r") as src:
                        safe_write_bytes(src, tools_dir / rel, member.filename)
        elif "setup" in low or "install" in low:
            if dry_run:
                print(f"  [DRY-RUN] Akan menjalankan installer CrossOver: {item} -> target install ke tools/NBA2K22_Tools/")
            else:
                tools_dir.mkdir(parents=True, exist_ok=True)
                subprocess.run([cx_wine, "--bottle", bottle_name, str(item)], check=False)
        else:
            safe_copy_file(item, tools_dir / item.name, item.name)
    else:
        print(f"  SKIP: pola nama file/folder belum dikenali ({item.name}).")

if not dry_run:
    print("\n==> Memperbarui AppDefaults NBA2K22.exe...")
    subprocess.run([sys.executable, configure_py], check=True)
PYEOF
