#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WORKSPACE="$(cd "${SCRIPT_DIR}/.." && pwd)"
GAME_DIR="${WORKSPACE}/NBA 2K22"
STUDIO_PY="${WORKSPACE}/studio/nba2k22_studio.py"
CONFIGURE_PY="${SCRIPT_DIR}/configure_crossover.py"
BACKUP_SH="${SCRIPT_DIR}/backup_saves.sh"
CX_WINE="/Applications/CrossOver Preview.app/Contents/SharedSupport/CrossOver/bin/wine"
BOTTLE_NAME="${CROSSOVER_BOTTLE:-Windows 10 Bottle}"
STUDIO_PORT=22022

BACKEND="dxmt"
NO_STUDIO=0
NO_BACKUP=0
EXTRA_ARGS=()

while [[ $# -gt 0 ]]; do
  case "$1" in
    --backend)
      BACKEND="${2:-dxmt}"
      shift 2
      ;;
    --no-studio)
      NO_STUDIO=1
      shift
      ;;
    --no-backup)
      NO_BACKUP=1
      shift
      ;;
    -h|--help)
      echo "Pemakaian: $0 [--backend dxmt|dxvk|d3dmetal] [--no-studio] [--no-backup]"
      exit 0
      ;;
    *)
      EXTRA_ARGS+=("$1")
      shift
      ;;
  esac
done

case "${BACKEND}" in
  dxmt|dxvk|d3dmetal) ;;
  *)
    echo "ERROR: Backend tidak dikenal '${BACKEND}'. Pilih: dxmt | dxvk | d3dmetal"
    exit 1
    ;;
esac

if [[ ! -x "${CX_WINE}" ]]; then
  echo "ERROR: CrossOver Preview wine tidak ditemukan di: ${CX_WINE}"
  exit 1
fi

if [[ ! -f "${GAME_DIR}/NBA2K22.exe" ]]; then
  echo "ERROR: NBA2K22.exe tidak ditemukan di: ${GAME_DIR}"
  exit 1
fi

echo "[1/4] Sinkronisasi konfigurasi CrossOver (AppDefaults NBA2K22.exe & Borderless)..."
python3 "${CONFIGURE_PY}"

if [[ "${NO_BACKUP}" -eq 0 && -x "${BACKUP_SH}" ]]; then
  echo "[2/4] Backup otomatis save & config..."
  "${BACKUP_SH}"
else
  echo "[2/4] Backup dilewati (--no-backup)"
fi

if [[ "${NO_STUDIO}" -eq 0 && -f "${STUDIO_PY}" ]]; then
  if ! lsof -iTCP:"${STUDIO_PORT}" -sTCP:LISTEN >/dev/null 2>&1; then
    echo "[3/4] Menyalakan Web Studio di http://127.0.0.1:${STUDIO_PORT} ..."
    nohup python3 "${STUDIO_PY}" --port "${STUDIO_PORT}" >/tmp/nba2k22_studio.log 2>&1 &
    sleep 0.6
  else
    echo "[3/4] Web Studio sudah berjalan di http://127.0.0.1:${STUDIO_PORT}"
  fi
else
  echo "[3/4] Web Studio dilewati (--no-studio)"
fi

echo "[4/4] Meluncurkan NBA 2K22 via CrossOver Preview 27.0 (backend=${BACKEND})..."
echo "      Web Control Panel : http://127.0.0.1:${STUDIO_PORT}"
echo "      Overlay Looyh Hook: tekan F8 di dalam game (bila NBA 2K22 Hook terpasang)"
echo "      Log Bridge        : ${GAME_DIR}/nba2k22_bridge/bridge.log"

cd "${GAME_DIR}"
if [[ ${#EXTRA_ARGS[@]} -gt 0 ]]; then
  exec "${CX_WINE}" --bottle "${BOTTLE_NAME}" --env "CX_GRAPHICS_BACKEND=${BACKEND}" "${GAME_DIR}/NBA2K22.exe" "${EXTRA_ARGS[@]}"
else
  exec "${CX_WINE}" --bottle "${BOTTLE_NAME}" --env "CX_GRAPHICS_BACKEND=${BACKEND}" "${GAME_DIR}/NBA2K22.exe"
fi
