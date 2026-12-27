#!/bin/sh
# 启动插件管理器：以正确的 DSG_APP_ID 启动 dde-shell 面板插件
# 背景：从应用菜单启动时，DDE 启动器会把 DSG_APP_ID 设为桌面文件名
# (dde-plugin-manager)，而 DConfig 的命名空间固定为 org.deepin.dde.shell，
# 必须显式覆盖，否则 D.Config 全部无效、开关无法写入。
set -e
export DSG_APP_ID=org.deepin.dde.shell
export QML_XHR_ALLOW_FILE_READ=1

# 再次启动时结束已有实例，重新从屏幕右侧弹出面板（对应剪切板的 Toggle 行为）
pkill -f 'dde-shell -p org.example.pluginmanager' 2>/dev/null || true
exec /usr/bin/dde-shell -p org.example.pluginmanager "$@"