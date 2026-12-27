# 小U同学集成：DDE 桌面小组件插件创建

该目录提供一套可直接安装到小U同学（UOS AI）的插件创建能力：

- **技能**：`skills/dde-plugin-creator`
  - 显示名称：**DDE 桌面小组件插件创建**
  - 作用：按用户需求生成、修改、校验和打包 DDE 桌面小组件插件。
  - 自带脚手架脚本和校验脚本，不依赖第三方 Python 库。
- **知识库文档**：技能内的 `references/DDE桌面小组件插件快速创建指南.md`
  - 用于 AI知识库检索和问答，也可作为人工参考。

## 安装

```bash
./install.sh
# 或分别执行：
./install.sh --skill-only
./install.sh --kb-only
```

安装脚本会：

1. 将技能复制到 `~/.uos-ai/skills/dde-plugin-creator/`。
2. 通过小U同学的 D-Bus 接口
   `org.deepin.copilot.chat.sendToKnowledgeBase` 导入快速创建指南。

安装后在小U同学中：

- 打开 **MCP&Skills → 我的Skills**，刷新列表，启用 **DDE 桌面小组件插件创建**。
- 打开 **AI知识库**，查看《DDE 桌面小组件插件快速创建指南》。
- 若列表没有即时更新，重启小U同学即可重新加载 `~/.uos-ai/skills`。

## 快速生成

直接对小U同学说：

> 使用 DDE 桌面小组件插件创建技能，帮我做一个显示系统时间的控件，Id 用
> org.example.myclock，需要设置页，并打包成可安装的 tar.gz。

技能会调用：

```bash
python3 ~/.uos-ai/skills/dde-plugin-creator/scripts/new_plugin.py \
  --id org.example.myclock --name "我的时钟" --out ./widgets --settings

python3 ~/.uos-ai/skills/dde-plugin-creator/scripts/validate_plugin.py \
  ./widgets/org.example.myclock
```

生成后按用户需求完善 `main.qml`，通过校验后打包，并在
`dde-plugin-manager` 的“新插件”中安装。
