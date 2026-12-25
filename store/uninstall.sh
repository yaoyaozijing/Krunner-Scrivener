#!/usr/bin/env bash
# Removes the files install.sh copied. Your settings are kept.
set -euo pipefail

DESTDIR="${DESTDIR:-}" # for testing only
MANIFEST="${XDG_DATA_HOME:-$HOME/.local/share}/scrivener-runner/store-install.txt"

if [[ ! -f "$MANIFEST" ]]; then
    echo 'Nothing to remove: the plugin was not installed by install.sh.'
    exit 0
fi
if command -v pacman >/dev/null && pacman -Qq krunner-scrivener >/dev/null 2>&1; then
    echo 'The files now belong to the package krunner-scrivener and are left alone.'
    rm -f "$MANIFEST"
    exit 0
fi

files=()
while IFS= read -r file; do
    # Only this plugin's own files, whatever the list says.
    case "$file" in
        *..*) ;;
        /usr/*/scrivener_runner.so | /usr/*/kcm_krunner_scrivener.so | \
        /usr/share/locale/*/LC_MESSAGES/scrivener_search.mo | \
        /usr/share/scrivener-search-plugin/config.json) files+=("$DESTDIR$file") ;;
    esac
done <"$MANIFEST"

if [[ ${#files[@]} -gt 0 ]]; then
    echo 'Removing the plugin (administrator password needed):'
    printf '  %s\n' "${files[@]}"
    sudo rm -f -- "${files[@]}"
    sudo rmdir -- "$DESTDIR/usr/share/scrivener-search-plugin" 2>/dev/null || true
fi
rm -f "$MANIFEST"
kquitapp6 krunner >/dev/null 2>&1 || true
echo 'Done. Your settings are still in ~/.config/scrivener-runner.'
