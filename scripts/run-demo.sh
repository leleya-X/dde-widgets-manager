#!/bin/bash
# 开发期直接运行插件管理器（不安装到用户目录）
# QML_XHR_ALLOW_FILE_READ=1 用于让 QML 读取本地 applets.json 清单
set -e
REPO="$(cd "$(dirname "$0")/.." && pwd)"
PKG="$REPO/org.example.pluginmanager"

python3 "$REPO/scripts/scan_applets.py" >/dev/null

exec env QML_XHR_ALLOW_FILE_READ=1 \
    DDE_SHELL_PLUGIN_PATH="$REPO" \
    DDE_SHELL_PACKAGE_PATH="$REPO" \
    /usr/bin/dde-shell -p org.example.pluginmanager
