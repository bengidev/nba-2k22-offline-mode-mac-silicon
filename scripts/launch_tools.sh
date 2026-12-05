#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WORKSPACE="$(cd "${SCRIPT_DIR}/.." && pwd)"
TOOLS_DIR="${WORKSPACE}/tools/NBA2K22_Tools"
CX_WINE="/Applications/CrossOver Preview.app/Contents/SharedSupport/CrossOver/bin/wine"
BOTTLE_NAME="${CROSSOVER_BOTTLE:-Windows 10 Bottle}"

TOOLS_EXE="${TOOLS_DIR}/NBA2K22 Tools.exe"
if [[ ! -f "${TOOLS_EXE}" ]]; then
  TOOLS_EXE="${TOOLS_DIR}/NBA2K22_Tools.exe"
fi
if [[ ! -f "${TOOLS_EXE}" && -d "${TOOLS_DIR}" ]]; then
  FOUND=$(find "${TOOLS_DIR}" -maxdepth 2 -iname "*tool*.exe" | head -n 1 || true)
  if [[ -n "${FOUND}" ]]; then
    TOOLS_EXE="${FOUND}"
  fi
fi

if [[ ! -f "${TOOLS_EXE}" ]]; then
  echo "NBA 2K22 Tools belum terpasang di ${TOOLS_DIR}."
  echo "Taruh NBA2K22_Tools_Setup_V1.0.1.exe ke nlsc_drop/ lalu jalankan ./scripts/install_nlsc_mods.sh."
  echo "Atau gunakan macOS Web Control Panel: http://127.0.0.1:22022"
  exit 1
fi

echo "Meluncurkan ${TOOLS_EXE} (Native Win32 C++) pada bottle & wineserver '${BOTTLE_NAME}'..."
cd "$(dirname "${TOOLS_EXE}")"
exec "${CX_WINE}" --bottle "${BOTTLE_NAME}" "${TOOLS_EXE}"
