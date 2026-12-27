# DDE 桌面小组件插件创建（小U同学技能包）

本压缩包把「DDE 桌面小组件插件创建」能力单独打包，可安装到 Deepin 小U同学（UOS AI）：

- 技能 `dde-plugin-creator`：`skills/dde-plugin-creator/SKILL.md`
- 参考文档《DDE 桌面小组件插件快速创建指南》：
  `skills/dde-plugin-creator/references/DDE桌面小组件插件快速创建指南.md`
- 脚手架脚本 `scripts/new_plugin.py` 与校验脚本 `scripts/validate_plugin.py`
- 安装器 `install.sh`

## 环境要求

- Deepin 25/27，已安装小U同学（`uos-ai`）并支持智能体 Skills。
- 小U同学 3.x 的系统默认技能目录为
  `/usr/lib/uos-ai-assistant/skills-default/`。
- `install.sh` 只需要 POSIX sh；技能脚本只使用 Python 3 标准库。

## 安装到系统（所有用户）

解压后执行：

```bash
sudo ./install.sh --system
```

技能会安装到：

```
/usr/lib/uos-ai-assistant/skills-default/dde-plugin-creator/
```

重启小U同学，或在 **MCP&Skills** 中刷新技能列表，启用
**DDE 桌面小组件插件创建**。

`--system` 只安装技能，不会把指南导入当前用户的 AI知识库。

## 只装当前用户 / 导入 AI知识库

```bash
./install.sh                # 当前用户技能 + 向当前用户 AI知识库导入指南
./install.sh --skill-only   # 只安装技能到 ~/.uos-ai/skills/
./install.sh --kb-only      # 只把指南导入当前用户 AI知识库
```

小U同学的技能查找优先级：`~/.uos-ai/skills/`（用户级） >
`~/.config/deepin/uos-ai-assistant/skills.conf` 中的自定义路径 >
`/usr/lib/uos-ai-assistant/skills-default/`（系统默认）。
同时安装全局和用户级时，用户级技能生效。

## 使用

直接对小U同学说：

> 使用 DDE 桌面小组件插件创建技能，帮我做一个显示系统时间的控件，Id 用
> org.example.myclock，需要设置页。

脚本路径：

```bash
python3 /usr/lib/uos-ai-assistant/skills-default/dde-plugin-creator/scripts/new_plugin.py \
  --id org.example.myclock --name "我的时钟" --out ./widgets --settings

python3 /usr/lib/uos-ai-assistant/skills-default/dde-plugin-creator/scripts/validate_plugin.py \
  ./widgets/org.example.myclock
```

生成后完善 `main.qml`，通过校验后打包，并在 `dde-plugin-manager` 的
**新插件** 中安装：

```bash
tar -czf org.example.myclock-1.0.tar.gz -C ./widgets org.example.myclock
```

用户级安装时，把脚本路径中的
`/usr/lib/uos-ai-assistant/skills-default` 换成 `~/.uos-ai/skills`。

## 手动导入 AI知识库

自动导入使用小U同学的 D-Bus 接口
`org.deepin.copilot.chat.sendToKnowledgeBase`，需要当前用户的图形会话正在运行。
如果自动导入失败，可把指南文件添加到小U同学的 **AI知识库**（AI知识库 → 添加文档）：

- 系统安装：
  `/usr/lib/uos-ai-assistant/skills-default/dde-plugin-creator/references/DDE桌面小组件插件快速创建指南.md`
- 用户安装：
  `~/.uos-ai/skills/dde-plugin-creator/references/DDE桌面小组件插件快速创建指南.md`

## 卸载

```bash
sudo rm -rf /usr/lib/uos-ai-assistant/skills-default/dde-plugin-creator
rm -rf ~/.uos-ai/skills/dde-plugin-creator
```

AI知识库中的《DDE 桌面小组件插件快速创建指南》需在小U同学中删除。

## 主要文件

| 文件 | 说明 |
|---|---|
| `install.sh` | 安装器（全局/用户级技能与 AI知识库导入） |
| `skills/dde-plugin-creator/SKILL.md` | 技能入口 |
| `skills/dde-plugin-creator/references/DDE桌面小组件插件快速创建指南.md` | 参考文档/知识库文档 |
| `skills/dde-plugin-creator/scripts/new_plugin.py` | 插件脚手架 |
| `skills/dde-plugin-creator/scripts/validate_plugin.py` | 插件校验 |
