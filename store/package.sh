#!/usr/bin/env bash
# Makes store/krunner-scrivener.tar.gz for the KDE Store (category "App Runners").
# The client needs the scripts at the top level of the archive, and unpacks it to
# a folder named after the file, so the name has no version.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."
STAGE="$(mktemp -d)"
trap 'rm -rf "$STAGE"' EXIT

cp --parents CMakeLists.txt LICENSE config/config.json po/*/scrivener_search.po \
    src/{scrivener-runner.json,krunnerplugin.cpp,kcm_scrivener.cpp} \
    src/{configfile,launcher,projectactions,projects,winesupport}.{cpp,h} "$STAGE"
install -m755 store/install.sh store/uninstall.sh "$STAGE"
install -m644 store/README.md "$STAGE"
tar -C "$STAGE" --owner=0 --group=0 --sort=name -czf store/krunner-scrivener.tar.gz $(ls "$STAGE")
tar -tzvf store/krunner-scrivener.tar.gz
