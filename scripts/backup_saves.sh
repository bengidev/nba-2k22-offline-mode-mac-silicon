#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WORKSPACE="$(cd "${SCRIPT_DIR}/.." && pwd)"
GAME_DIR="${WORKSPACE}/NBA 2K22"
BOTTLE_NAME="${CROSSOVER_BOTTLE:-Windows 10 Bottle}"
BOTTLE_DIR="${CROSSOVER_BOTTLE_DIR:-${HOME}/Library/Application Support/CrossOver/Bottles/${BOTTLE_NAME}}"
ROAMING_2K="${BOTTLE_DIR}/drive_c/users/crossover/AppData/Roaming/2K Sports/NBA 2K22"
STEAM_SETTINGS="${GAME_DIR}/data/steam/steam_settings"

STAMP="$(date +%Y%m%d_%H%M%S)"
BACKUP_ROOT="${WORKSPACE}/backups/saves"
DEST="${BACKUP_ROOT}/${STAMP}"
mkdir -p "${DEST}"

COUNT=0

if [[ -d "${STEAM_SETTINGS}" ]]; then
  mkdir -p "${DEST}/steam_settings"
  rsync -a --exclude="img/" "${STEAM_SETTINGS}/" "${DEST}/steam_settings/"
  N1=$(find "${DEST}/steam_settings" -type f | wc -l | tr -d ' ')
  COUNT=$((COUNT + N1))
fi

if [[ -f "${GAME_DIR}/NBA2K22.ini" ]]; then
  cp -p "${GAME_DIR}/NBA2K22.ini" "${DEST}/NBA2K22.ini"
  COUNT=$((COUNT + 1))
fi

if [[ -d "${ROAMING_2K}" ]]; then
  mkdir -p "${DEST}/roaming_nba2k22"
  rsync -a "${ROAMING_2K}/" "${DEST}/roaming_nba2k22/"
  N2=$(find "${DEST}/roaming_nba2k22" -type f | wc -l | tr -d ' ')
  COUNT=$((COUNT + N2))
fi

# Pertahankan maksimal 15 backup terbaru
if [[ -d "${BACKUP_ROOT}" ]]; then
  OLD_DIRS=$(ls -1dt "${BACKUP_ROOT}"/*/ 2>/dev/null | tail -n +16 || true)
  if [[ -n "${OLD_DIRS}" ]]; then
    while IFS= read -r d; do
      [[ -n "${d}" ]] && rm -rf "${d}"
    done <<< "${OLD_DIRS}"
  fi
fi

echo "Backup selesai (${COUNT} file) -> ${DEST}"
