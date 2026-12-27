#!/bin/bash
# 开发期直接运行插件管理器（不安装到用户目录；使用 start-manager.sh 设置正确的 DSG_APP_ID）
set -e
REPO="$(cd "$(dirname "$0")/.." && pwd)"
python3 "$REPO/scripts/scan_applets.py" >/dev/null

export DDE_SHELL_PLUGIN_PATH="$REPO"
export DDE_SHELL_PACKAGE_PATH="$REPO"
exec "$REPO/scripts/start-manager.sh"
