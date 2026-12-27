#!/bin/sh
# 把 DDE 桌面小组件插件创建技能打包成 UOS AI 可直接导入的 .skill 包。
set -eu

SELF_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
REPO_ROOT=$(CDPATH= cd -- "$SELF_DIR/../.." && pwd)
SKILL_NAME=dde-plugin-creator
SKILL_DIR="$SELF_DIR/skills/$SKILL_NAME"
OUT_DIR=$(CDPATH= cd -- "$REPO_ROOT/.." && pwd)

usage() {
    cat <<EOF
用法：./make-package.sh [--output 目录]

  --output  输出目录，默认仓库上一级目录（工作空间）

生成：$SKILL_NAME.skill
格式：UOS AI 可直接导入的 Skill 包（ZIP 容器），顶层目录为 $SKILL_NAME/，
      包含 SKILL.md、references/、scripts/ 和 LICENSE。
EOF
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --output)
            [ "$#" -ge 2 ] || { echo "error: --output 需要参数" >&2; exit 2; }
            OUT_DIR=$2
            shift 2
            ;;
        -h|--help) usage; exit 0 ;;
        *) echo "error: unknown option: $1" >&2; exit 2 ;;
    esac
done

mkdir -p "$OUT_DIR"
OUT_DIR=$(CDPATH= cd -- "$OUT_DIR" && pwd)
OUT="$OUT_DIR/$SKILL_NAME.skill"

python3 - "$SKILL_DIR" "$OUT" <<'PY'
import re
import sys
import zipfile
from pathlib import Path

src = Path(sys.argv[1]).resolve()
out = Path(sys.argv[2]).resolve()

skill_md = src / "SKILL.md"
if not skill_md.is_file():
    sys.exit(f"error: missing {skill_md}")

text = skill_md.read_text(encoding="utf-8")
match = re.match(r"^---\n(.*?)\n---", text, re.S)
if not match:
    sys.exit("error: SKILL.md has no YAML front matter")
front = match.group(1)


def field(key):
    m = re.search(rf"^{key}:\s*(.*)$", front, re.M)
    return m.group(1).strip().strip("\"'") if m else ""


name = field("name")
description = field("description")
if name != src.name:
    sys.exit(f"error: skill name '{name}' does not match directory '{src.name}'")
if not re.fullmatch(r"[a-z0-9-]+", name):
    sys.exit("error: skill name must be lowercase letters, digits and hyphens")
if not description:
    sys.exit("error: SKILL.md has no description")
if "<" in description or ">" in description:
    sys.exit("error: description must not contain angle brackets")
if len(description) > 1024:
    sys.exit("error: description is longer than 1024 characters")

exclude_dirs = {"__pycache__", "node_modules"}
exclude_files = {".DS_Store"}

with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as archive:
    for path in sorted(src.rglob("*")):
        if not path.is_file():
            continue
        rel = path.relative_to(src.parent)
        if any(part in exclude_dirs for part in rel.parts):
            continue
        if path.name in exclude_files or path.suffix == ".pyc":
            continue
        archive.write(path, rel.as_posix())

print(f"packaged: {out}")
PY

echo "built: $OUT"
if command -v sha256sum >/dev/null 2>&1; then
    (cd "$OUT_DIR" && sha256sum "$SKILL_NAME.skill")
fi
