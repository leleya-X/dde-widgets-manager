#!/bin/sh
# 把 DDE 桌面小组件插件创建技能打包成独立压缩包。
set -eu

SELF_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
REPO_ROOT=$(CDPATH= cd -- "$SELF_DIR/../.." && pwd)
VERSION=1.0.0
OUT_DIR=$(CDPATH= cd -- "$REPO_ROOT/.." && pwd)

usage() {
    cat <<EOF
用法：./make-package.sh [--version 版本] [--output 目录]

  --version  技能包版本，默认 $VERSION
  --output   输出目录，默认仓库上一级目录（工作空间）

生成：dde-plugin-creator-<版本>.tar.gz
包内顶层目录为 dde-plugin-creator-<版本>/，包含技能、参考文档和安装器。
EOF
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --version)
            [ "$#" -ge 2 ] || { echo "error: --version 需要参数" >&2; exit 2; }
            VERSION=$2
            shift 2
            ;;
        --output)
            [ "$#" -ge 2 ] || { echo "error: --output 需要参数" >&2; exit 2; }
            OUT_DIR=$2
            shift 2
            ;;
        -h|--help) usage; exit 0 ;;
        *) echo "error: unknown option: $1" >&2; exit 2 ;;
    esac
done

case "$VERSION" in
    ""|*[!A-Za-z0-9._-]*)
        echo "error: 版本号只能包含字母、数字、点、下划线和短横线" >&2
        exit 2
        ;;
esac

mkdir -p "$OUT_DIR"
OUT_DIR=$(CDPATH= cd -- "$OUT_DIR" && pwd)
TMP=$(mktemp -d "${TMPDIR:-/tmp}/dde-plugin-creator.XXXXXX")
trap 'rm -rf "$TMP"' 0 HUP INT TERM

STAGE="$TMP/dde-plugin-creator-$VERSION"
mkdir -p "$STAGE/skills"
cp -a "$SELF_DIR/skills/dde-plugin-creator" "$STAGE/skills/"
find "$STAGE" -type d -name __pycache__ -prune -exec rm -rf {} +
find "$STAGE" -type f -name '*.pyc' -delete
install -m 644 "$SELF_DIR/PACKAGE-README.md" "$STAGE/README.md"
install -m 755 "$SELF_DIR/install.sh" "$STAGE/install.sh"
install -m 644 "$REPO_ROOT/LICENSE" "$STAGE/LICENSE"

OUT="$OUT_DIR/dde-plugin-creator-$VERSION.tar.gz"
tar -czf "$OUT" -C "$TMP" "dde-plugin-creator-$VERSION"

echo "built: $OUT"
if command -v sha256sum >/dev/null 2>&1; then
    (cd "$OUT_DIR" && sha256sum "dde-plugin-creator-$VERSION.tar.gz")
fi
