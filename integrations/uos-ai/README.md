# 小U同学集成：DDE 桌面小组件插件创建

该目录提供一套可直接安装到小U同学（UOS AI）的插件创建能力：

- **技能**：`skills/dde-plugin-creator`
  - 技能名：`dde-plugin-creator`（中文说明：DDE 桌面小组件插件创建）
  - 作用：按用户需求生成、修改、校验和打包 DDE 桌面小组件插件。
  - 自带脚手架脚本和校验脚本，不依赖第三方 Python 库。
- **知识库文档**：技能内的 `references/DDE桌面小组件插件快速创建指南.md`
  - 用于 AI知识库检索和问答，也可作为人工参考。

## 安装方式

### 随小组件管理器 deb 包安装（推荐）

`dde-widgets-manager` 的 deb 包会把技能安装到小U同学的**系统默认技能目录**：

```
/usr/lib/uos-ai-assistant/skills-default/dde-plugin-creator/
```

安装或升级小组件管理器后，机器上所有用户的小U同学都会自动发现该技能，无需运行本目录
的脚本。新安装的技能可能需要重启小U同学或在 **MCP&Skills** 中刷新列表后才显示。

小U同学的技能查找优先级为：`~/.uos-ai/skills/`（用户级） >
`~/.config/deepin/uos-ai-assistant/skills.conf` 中的自定义路径 >
`/usr/lib/uos-ai-assistant/skills-default/`（系统默认）。用户级同名技能会覆盖
系统默认技能。

### 从源码树安装（开发/按用户覆盖）

```bash
./install.sh
# 或分别执行：
sudo ./install.sh --system   # 只安装到系统默认技能目录
./install.sh --skill-only
./install.sh --kb-only
```

安装脚本会：

1. 将技能复制到 `~/.uos-ai/skills/dde-plugin-creator/`（用户级，会覆盖系统默认技能）。
2. 通过小U同学的 D-Bus 接口
   `org.deepin.copilot.chat.sendToKnowledgeBase` 导入快速创建指南到当前用户的 AI知识库。

安装后在小U同学中：

- 打开 **MCP&Skills → 我的Skills**，刷新列表，启用 **dde-plugin-creator**。
- 打开 **AI知识库**，查看《DDE 桌面小组件插件快速创建指南》。
- 若列表没有即时更新，重启小U同学即可重新加载技能目录。

### 独立 .skill 压缩包

不发布或安装小组件管理器 deb 时，可以把这项能力单独打包：

```bash
./make-package.sh
# 默认生成到仓库上一级目录（工作空间）：dde-plugin-creator.skill
```

可用 `--output` 修改输出目录。`.skill` 是 UOS AI 支持的 Skill 包（ZIP），
顶层目录为 `dde-plugin-creator/`，包含 `SKILL.md`、参考指南、脚手架/校验脚本和
`LICENSE`。在小U同学中打开 **设置 → 智能体 Skills → 导入 Skill**，选择该文件，
技能会安装到 `~/.uos-ai/skills/dde-plugin-creator/`。

## 快速生成

直接对小U同学说：

> 使用 DDE 桌面小组件插件创建技能，帮我做一个显示系统时间的控件，Id 用
> org.example.myclock，需要设置页，并打包成可安装的 tar.gz。

技能会调用：

```bash
python3 /usr/lib/uos-ai-assistant/skills-default/dde-plugin-creator/scripts/new_plugin.py \
  --id org.example.myclock --name "我的时钟" --out ./widgets --settings

python3 /usr/lib/uos-ai-assistant/skills-default/dde-plugin-creator/scripts/validate_plugin.py \
  ./widgets/org.example.myclock
```

生成后按用户需求完善 `main.qml`，通过校验后打包，并在
`dde-plugin-manager` 的“新插件”中安装。
