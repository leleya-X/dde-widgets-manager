#!/bin/bash
# 打包 dde-widgets-manager 为 .deb（不依赖 debhelper/fakeroot）
set -e
REPO="$(cd "$(dirname "$0")/.." && pwd)"
cd "$REPO"

VERSION="$(dpkg-parsechangelog -S Version)"
ARCH="$(dpkg-architecture -qDEB_HOST_ARCH)"
make -f debian/rules install >/dev/null
mkdir -p dist
OUT="dist/dde-widgets-manager_${VERSION}_${ARCH}.deb"
dpkg-deb --root-owner-group -b debian/dde-widgets-manager "$OUT" >/dev/null
make -f debian/rules clean >/dev/null

echo "built: $REPO/$OUT"
dpkg-deb -I "$OUT" | sed -n '1,22p'
