#!/bin/bash
# 用户级安装到 ~/.local/share/dde-shell（无需 root），并写自启动/应用菜单入口
set -e
REPO="$(cd "$(dirname "$0")/.." && pwd)"
PKG="$REPO/org.example.pluginmanager"
DEST="$HOME/.local/share/dde-shell/org.example.pluginmanager"
HELPER_DIR="$HOME/.local/share/dde-plugin-manager"
AUTOSTART="$HOME/.config/autostart/org.example.pluginmanager.desktop"
APPDESK="$HOME/.local/share/applications/dde-plugin-manager.desktop"

mkdir -p "$(dirname "$DEST")" "$HELPER_DIR"
rm -rf "$DEST"
cp -r "$PKG" "$DEST"
python3 "$REPO/scripts/scan_applets.py" --output "$DEST/applets.json"

install -m 755 "$REPO/scripts/start-manager.sh" "$HELPER_DIR/start-manager.sh"
install -m 755 "$REPO/scripts/scan_applets.py" "$HELPER_DIR/scan_applets.py"

mkdir -p "$(dirname "$AUTOSTART")" "$(dirname "$APPDESK")"
cat > "$AUTOSTART" <<EOF
[Desktop Entry]
Type=Application
Name=DDE Plugin Manager
Exec=$HELPER_DIR/start-manager.sh
OnlyShowIn=DDE;
X-GNOME-Autostart-enabled=true
EOF

cat > "$APPDESK" <<EOF
[Desktop Entry]
Type=Application
Name=DDE Plugin Manager
Name[zh_CN]=DDE 插件管理器
Comment=Manage dde-shell applet enable state via DConfig
Exec=$HELPER_DIR/start-manager.sh
Icon=preferences-system
Terminal=false
Categories=Utility;Settings;
OnlyShowIn=DDE;
EOF

echo "installed plugin: $DEST"
echo "helper: $HELPER_DIR"
echo "autostart: $AUTOSTART"
echo "app menu: $APPDESK"