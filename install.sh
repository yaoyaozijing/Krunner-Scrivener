#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
PREFIX="$HOME/.local"
PLUGIN_DIR="$PREFIX/lib/qt6/plugins/kf6/krunner"
PLUGIN="$PLUGIN_DIR/scrivener_runner.so"
KCM_DIR="$PLUGIN_DIR/kcms"
KCM="$KCM_DIR/kcm_krunner_scrivener.so"
CONFIG_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/scrivener-runner"
ENV_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/plasma-workspace/env"
ENV_FILE="$ENV_DIR/scrivener-runner.sh"
LOCALE_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/locale"

# Messages: English by default, Chinese / Japanese chosen from the locale.
case "${LC_ALL:-${LC_MESSAGES:-${LANG:-}}}" in
  zh*) MSG_LANG=zh ;;
  ja*) MSG_LANG=ja ;;
  *)   MSG_LANG=en ;;
esac
t() { # t <key> [arg]
  case "$MSG_LANG:$1" in
    en:no_root)   echo "Please do not run this with sudo; it installs into your user directory." ;;
    zh:no_root)   echo "请不要使用 sudo；本脚本安装到当前用户目录。" ;;
    ja:no_root)   echo "sudo では実行しないでください。このスクリプトはユーザーディレクトリにインストールします。" ;;
    en:removed)   echo "Removed the Scrivener KRunner search plugin and its environment script." ;;
    zh:removed)   echo "已移除 Scrivener KRunner 搜索插件和环境配置。" ;;
    ja:removed)   echo "Scrivener KRunner 検索プラグインと環境設定を削除しました。" ;;
    en:kept)      echo "User config kept: $2" ;;
    zh:kept)      echo "保留用户配置：$2" ;;
    ja:kept)      echo "ユーザー設定は残しました: $2" ;;
    en:relogin_rm) echo "Log out and back in to Plasma to clear the old QT_PLUGIN_PATH." ;;
    zh:relogin_rm) echo "请注销并重新登录 Plasma，以清除旧的 QT_PLUGIN_PATH 环境。" ;;
    ja:relogin_rm) echo "古い QT_PLUGIN_PATH を反映させるため、Plasma からログアウトして再ログインしてください。" ;;
    en:usage)     echo "Usage: $2 [--uninstall]" ;;
    zh:usage)     echo "用法：$2 [--uninstall]" ;;
    ja:usage)     echo "使い方: $2 [--uninstall]" ;;
    en:missing_dep) echo "Missing dependency: $2" ;;
    zh:missing_dep) echo "缺少依赖：$2" ;;
    ja:missing_dep) echo "依存パッケージが見つかりません: $2" ;;
    en:no_built)  echo "Build succeeded but $2 was not found." ;;
    zh:no_built)  echo "构建成功但未找到 $2。" ;;
    ja:no_built)  echo "ビルドは成功しましたが $2 が見つかりません。" ;;
    en:done)      printf '\nInstallation finished.\nAfter the first install or an update, log out and back in to Plasma, then press Alt+Space and type scrivener.\nRestarting KRunner alone does not refresh the environment of the running Plasma session.\n\nTo diagnose right away, run:\n' ;;
    zh:done)      printf '\n安装完成。\n首次安装或更新后，请注销并重新登录 Plasma，再按 Alt+Space 输入 scrivener。\n仅重启 KRunner 不会刷新当前 Plasma 会话的环境变量。\n\n立即诊断可执行：\n' ;;
    ja:done)      printf '\nインストールが完了しました。\n初回インストールまたは更新後は、Plasma からログアウトして再ログインし、Alt+Space を押して scrivener と入力してください。\nKRunner を再起動するだけでは、実行中の Plasma セッションの環境変数は更新されません。\n\nすぐに診断するには次を実行します:\n' ;;
  esac
}

if [[ "$(id -u)" -eq 0 ]]; then
  t no_root >&2
  exit 1
fi

restart_krunner() {
  if command -v kquitapp6 >/dev/null 2>&1; then kquitapp6 krunner >/dev/null 2>&1 || true; fi
}

if [[ "${1:-}" == "--uninstall" ]]; then
  rm -f "$KCM"
  rm -f "$PLUGIN" "$PREFIX/lib/plugins/kf6/krunner/scrivener_runner.so" "$HOME/.local/lib/plugins/kf6/krunner/scrivener_runner.so"
  rm -f "$ENV_FILE"
  rm -f "$LOCALE_DIR"/*/LC_MESSAGES/scrivener_search.mo
  restart_krunner
  t removed
  t kept "$CONFIG_DIR/config.json"
  t relogin_rm
  exit 0
fi
if [[ $# -gt 0 ]]; then t usage "$0" >&2; exit 2; fi

for cmd in cmake c++; do
  command -v "$cmd" >/dev/null 2>&1 || { t missing_dep "$cmd" >&2; exit 1; }
done

cmake -S "$ROOT" -B "$ROOT/build" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$PREFIX" \
  -DKDE_INSTALL_PLUGINDIR=lib/qt6/plugins
cmake --build "$ROOT/build" --parallel
cmake --install "$ROOT/build" --prefix "$PREFIX"

mkdir -p "$PLUGIN_DIR" "$CONFIG_DIR" "$ENV_DIR"
BUILT_PLUGIN="$(find "$ROOT/build" -type f -name 'scrivener_runner.so' -print -quit)"
if [[ -z "$BUILT_PLUGIN" ]]; then
  t no_built scrivener_runner.so >&2
  exit 1
fi
if [[ "$BUILT_PLUGIN" != "$PLUGIN" ]]; then install -m 755 "$BUILT_PLUGIN" "$PLUGIN"; fi

# Settings dialog (KCM) shown by the configure button in System Settings.
BUILT_KCM="$(find "$ROOT/build" -type f -name 'kcm_krunner_scrivener.so' -print -quit)"
if [[ -z "$BUILT_KCM" ]]; then
  t no_built kcm_krunner_scrivener.so >&2
  exit 1
fi
mkdir -p "$KCM_DIR"
if [[ "$BUILT_KCM" != "$KCM" ]]; then install -m 755 "$BUILT_KCM" "$KCM"; fi

if [[ ! -f "$CONFIG_DIR/config.json" ]]; then
  install -m 600 "$ROOT/config/config.json" "$CONFIG_DIR/config.json"
fi

# Plasma sources scripts in this directory at login. This adds the user plugin
# tree to Qt's runtime search path; restarting krunner alone cannot refresh the
# environment inherited by the current Plasma session.
cat > "$ENV_FILE" <<'ENVEOF'
#!/bin/sh
SCRIVENER_QT_PLUGIN_DIR="$HOME/.local/lib/qt6/plugins"
case ":${QT_PLUGIN_PATH:-}:" in
  *":$SCRIVENER_QT_PLUGIN_DIR:"*) ;;
  *) export QT_PLUGIN_PATH="$SCRIVENER_QT_PLUGIN_DIR${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}" ;;
esac
ENVEOF
chmod 755 "$ENV_FILE"

restart_krunner
t done
cat <<'INSTALL_DONE'
  QT_PLUGIN_PATH="$HOME/.local/lib/qt6/plugins" QT_DEBUG_PLUGINS=1 krunner 2>&1 | tee /tmp/scrivener-krunner.log
INSTALL_DONE
