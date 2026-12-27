#!/bin/sh
# 将 DDE 桌面小组件插件创建技能安装到小U同学，并把快速创建指南导入 AI知识库。
set -e
SELF_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
SKILL_NAME=dde-plugin-creator
SKILL_SRC="$SELF_DIR/skills/$SKILL_NAME"
SKILL_DEST_BASE="${UOS_AI_SKILL_DIR:-$HOME/.uos-ai/skills}"
SKILL_DEST="$SKILL_DEST_BASE/$SKILL_NAME"
SYSTEM_SKILL_BASE="${UOS_AI_SYSTEM_SKILL_DIR:-/usr/lib/uos-ai-assistant/skills-default}"

usage() {
    cat <<EOF
用法：./install.sh [--system | --skill-only | --kb-only]

  （无参数）    安装到当前用户目录并导入知识库
  --system      安装到系统默认技能目录（需要 root；不导入知识库）
  --skill-only  只安装技能到 ~/.uos-ai/skills
  --kb-only     只导入知识库文档

--system 安装到 $SYSTEM_SKILL_BASE/，
所有用户的小U同学都可以发现；用户级同名技能会覆盖系统默认技能。
安装后请在小U同学的 MCP&Skills 中刷新列表；必要时重启小U同学。
EOF
}

INSTALL_SKILL=1
IMPORT_KB=1
INSTALL_SYSTEM=0
case "${1:-}" in
    --system) INSTALL_SYSTEM=1; IMPORT_KB=0 ;;
    --skill-only) IMPORT_KB=0 ;;
    --kb-only) INSTALL_SKILL=0 ;;
    -h|--help) usage; exit 0 ;;
    "") ;;
    *) echo "error: unknown option: $1" >&2; exit 2 ;;
esac

if [ "$INSTALL_SYSTEM" -eq 1 ]; then
    if [ "$(id -u)" -ne 0 ]; then
        echo "error: --system 需要 root 权限，请执行 sudo ./install.sh --system" >&2
        exit 1
    fi
    SKILL_DEST_BASE="$SYSTEM_SKILL_BASE"
    SKILL_DEST="$SKILL_DEST_BASE/$SKILL_NAME"
fi

case "$SKILL_DEST_BASE" in
    ""|"/")
        echo "error: refusing to use '$SKILL_DEST_BASE' as the skill directory" >&2
        exit 2
        ;;
esac

if [ "$INSTALL_SKILL" -eq 1 ] && [ "$INSTALL_SYSTEM" -eq 0 ] &&
   [ -d "$SYSTEM_SKILL_BASE/$SKILL_NAME" ]; then
    echo "note: 已检测到系统默认技能；本次用户级安装会覆盖它（用户级优先）。" >&2
fi

KB_FILE=""
if [ "$INSTALL_SKILL" -eq 1 ]; then
    mkdir -p "$SKILL_DEST_BASE"
    rm -rf "$SKILL_DEST"
    cp -R "$SKILL_SRC" "$SKILL_DEST"
    chmod 755 "$SKILL_DEST/scripts"/*.py
    chmod 644 "$SKILL_DEST/SKILL.md" "$SKILL_DEST"/references/*.md
    if [ "$INSTALL_SYSTEM" -eq 1 ]; then
        chown -R 0:0 "$SKILL_DEST"
    fi
    KB_FILE="$SKILL_DEST/references/DDE桌面小组件插件快速创建指南.md"
    echo "installed skill: $SKILL_DEST"
else
    KB_FILE="$SKILL_SRC/references/DDE桌面小组件插件快速创建指南.md"
fi

if [ "$IMPORT_KB" -eq 1 ]; then
    if command -v dbus-send >/dev/null 2>&1 &&
       dbus-send --session --dest=com.deepin.copilot --print-reply \
           /org/deepin/copilot/chat org.deepin.copilot.chat.sendToKnowledgeBase \
           array:string:"$KB_FILE" >/dev/null 2>&1; then
        echo "knowledge base import requested: $KB_FILE"
    else
        echo "warning: 无法通过小U同学的 D-Bus 接口导入知识库。" >&2
        echo "请在小U同学中手动导入：打开 AI知识库 → 添加文档 → 选择" >&2
        echo "  $KB_FILE" >&2
        exit 1
    fi
fi

if [ "$INSTALL_SYSTEM" -eq 1 ]; then
    echo "system skill installed: $SKILL_DEST"
    echo "如需把指南加入当前用户的 AI知识库，再以普通用户执行：./install.sh --kb-only"
fi
echo "next: open 小U同学 > MCP&Skills 刷新技能列表"
