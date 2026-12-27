#!/bin/bash
# 打包 dde-plugin-manager 为 .deb（不依赖 debhelper/fakeroot）
set -e
REPO="$(cd "$(dirname "$0")/.." && pwd)"
cd "$REPO"

chmod +x debian/rules debian/postinst debian/postrm debian/dde-plugin-manager-scan \
         scripts/scan_applets.py scripts/run-demo.sh scripts/install.sh

VERSION="$(dpkg-parsechangelog -S Version)"
make -f debian/rules install >/dev/null
mkdir -p dist
OUT="dist/dde-plugin-manager_${VERSION}_all.deb"
dpkg-deb --root-owner-group -b debian/dde-plugin-manager "$OUT" >/dev/null
make -f debian/rules clean >/dev/null

echo "built: $REPO/$OUT"
dpkg-deb -I "$OUT" | sed -n '1,25p'