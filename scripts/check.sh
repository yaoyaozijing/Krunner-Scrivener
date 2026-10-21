#!/usr/bin/env bash
set -u
PLUGIN="$HOME/.local/lib/qt6/plugins/kf6/krunner/scrivener_runner.so"
KCM="$HOME/.local/lib/qt6/plugins/kf6/krunner/kcms/kcm_krunner_scrivener.so"
CONFIG="${XDG_CONFIG_HOME:-$HOME/.config}/scrivener-runner/config.json"
SETTINGS="${XDG_CONFIG_HOME:-$HOME/.config}/Scrivener/Scrivener.conf"

printf 'Plugin:   %s\n' "$PLUGIN"
if [[ -f "$PLUGIN" ]]; then file "$PLUGIN"; else echo 'MISSING'; fi
printf '\nSettings dialog (KCM): %s\n' "$KCM"
if [[ -f "$KCM" ]]; then file "$KCM"; else echo 'MISSING'; fi
printf '\nConfig:   %s\n' "$CONFIG"
[[ -f "$CONFIG" ]] && cat "$CONFIG" || echo 'MISSING'
printf '\nScrivener settings: %s\n' "$SETTINGS"
[[ -f "$SETTINGS" ]] && grep -nE 'FavoriteProjects|Recent' "$SETTINGS" || echo 'Settings file or keys not found (verify Scrivener config location).'
printf '\nDependencies:\n'
if [[ -f "$PLUGIN" ]]; then ldd "$PLUGIN" | grep -E 'not found|KF6|Qt6' || true; fi
printf '\nQT_PLUGIN_PATH=%s\n' "${QT_PLUGIN_PATH:-<unset>}"

printf '\nBaloo indexed .scrivx search:\n'
if [[ -f "$CONFIG" ]] && grep -Eq '"search_indexed_scrivx"[[:space:]]*:[[:space:]]*true' "$CONFIG"; then
  BALOO_SEARCH="$(command -v baloosearch6 || command -v baloosearch || true)"
  if [[ -n "$BALOO_SEARCH" ]]; then
    printf 'Command: %s\n' "$BALOO_SEARCH"
    "$BALOO_SEARCH" 'filename:scrivx' 2>&1 | grep -i '\.scrivx$' | head -n 10 || true
  else
    echo 'Enabled in config, but baloosearch6/baloosearch is not installed.'
  fi
else
  echo 'Disabled (set "search_indexed_scrivx": true in config.json to enable).'
fi
