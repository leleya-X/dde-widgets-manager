#!/bin/bash
# 安装到用户级 dde-shell 目录（无需 root）并生成自启动 .desktop
set -e
REPO="$(cd "$(dirname "$0")/.." && pwd)"
PKG="$REPO/org.example.pluginmanager"
DEST="$HOME/.local/share/dde-shell/org.example.pluginmanager"
AUTOSTART="$HOME/.config/autostart/org.example.pluginmanager.desktop"

mkdir -p "$(dirname "$DEST")"
rm -rf "$DEST"
cp -r "$PKG" "$DEST"
python3 "$REPO/scripts/scan_applets.py" --output "$DEST/applets.json"

mkdir -p "$(dirname "$AUTOSTART")"
cat > "$AUTOSTART" <<EOF
[Desktop Entry]
Type=Application
Name=DDE Plugin Manager
Comment=Manage dde-shell applet enable state via DConfig
Exec=env QML_XHR_ALLOW_FILE_READ=1 /usr/bin/dde-shell -p org.example.pluginmanager
OnlyShowIn=DDE;
X-GNOME-Autostart-enabled=true
EOF

echo "installed: $DEST"
echo "autostart: $AUTOSTART"
