#!/usr/bin/env bash
# Builds the KRunner plugin and installs it into the system plugin folder, the
# only place KRunner looks in on every distribution. Run by KDE's "Get New
# Plugins" in a terminal; asks for the administrator password to copy the files.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"

DESTDIR="${DESTDIR:-}" # for testing only
MANIFEST="${XDG_DATA_HOME:-$HOME/.local/share}/scrivener-runner/store-install.txt"

die() { printf '\nError: %s\n' "$*" >&2; exit 1; }
ask() { local answer; read -r -p "$1 [y/N] " answer && [[ "$answer" == [yY]* ]]; }

[[ $EUID -ne 0 ]] || die 'Run this as your normal user, not as root.'
if [[ -e /run/ostree-booted ]]; then
    die 'This system has a read-only /usr, so the plugin cannot be installed this way.'
fi
command -v sudo >/dev/null || die 'sudo is needed to install into the system folders.'
if command -v pacman >/dev/null && pacman -Qq krunner-scrivener >/dev/null 2>&1; then
    die 'The package krunner-scrivener is already installed. Update it with your AUR helper, or remove it first.'
fi

# Build requirements
missing=()
for tool in cmake make c++ msgfmt; do
    command -v "$tool" >/dev/null || missing+=("$tool")
done

BUILD="$(mktemp -d)"
trap 'rm -rf "$BUILD"' EXIT

configure() {
    cmake -S . -B "$BUILD" -G 'Unix Makefiles' -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr \
        -DBUILD_APPLET=OFF -DBUILD_TESTING=OFF -Wno-dev >"$BUILD.log" 2>&1
}
trap 'rm -rf "$BUILD" "$BUILD.log"' EXIT

echo 'Checking the build requirements…'
if [[ ${#missing[@]} -gt 0 ]] || ! configure; then
    if [[ ${#missing[@]} -gt 0 ]]; then echo "Missing: ${missing[*]}"; else grep -A3 'CMake Error' "$BUILD.log" | head -n 12 || true; fi
    if command -v pacman >/dev/null; then
        deps=(sudo pacman -S --needed base-devel cmake extra-cmake-modules gettext qt6-base kcoreaddons ki18n kio krunner kcmutils)
    elif command -v apt-get >/dev/null; then
        deps=(sudo apt-get install build-essential cmake extra-cmake-modules gettext qt6-base-dev libkf6coreaddons-dev
              libkf6i18n-dev libkf6kio-dev libkf6runner-dev libkf6kcmutils-dev)
    elif command -v dnf >/dev/null || command -v zypper >/dev/null; then
        manager=dnf; command -v dnf >/dev/null || manager=zypper
        deps=(sudo "$manager" install gcc-c++ make cmake extra-cmake-modules gettext 'cmake(Qt6Widgets)' 'cmake(KF6CoreAddons)'
              'cmake(KF6I18n)' 'cmake(KF6KIO)' 'cmake(KF6Runner)' 'cmake(KF6KCMUtils)')
    else
        die 'Install a C++ compiler, CMake, extra-cmake-modules, gettext and the development files of Qt 6 and KDE Frameworks 6 (CoreAddons, I18n, KIO, Runner, KCMUtils), then try again.'
    fi
    printf '\nThe packages needed to build the plugin can be installed with:\n  %s\n\n' "${deps[*]}"
    ask 'Run this command now?' || die 'Build requirements are missing.'
    "${deps[@]}"
    rm -rf "$BUILD"; mkdir "$BUILD"
    configure || { cat "$BUILD.log" >&2; die 'The build could not be configured.'; }
fi

echo 'Building…'
cmake --build "$BUILD" --parallel "$(nproc)" >"$BUILD.log" 2>&1 || { tail -n 40 "$BUILD.log" >&2; die 'The build failed.'; }

echo 'Installing (administrator password needed)…'
sudo env DESTDIR="$DESTDIR" cmake --install "$BUILD" >/dev/null
mkdir -p "$(dirname "$MANIFEST")"
{ cat "$BUILD/install_manifest.txt"; echo; } | sed '/^$/d' >"$MANIFEST"

kquitapp6 krunner >/dev/null 2>&1 || true
printf '\nDone. Open KRunner (Alt+Space) and type "scrivener".\n'
echo 'Settings: System Settings > Search > Plasma Search > Scrivener Projects.'
