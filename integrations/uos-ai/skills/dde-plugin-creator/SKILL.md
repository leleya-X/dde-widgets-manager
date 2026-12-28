---
name: dde-plugin-creator
description: DDE 桌面小组件插件创建。当用户想创建、修改、生成、校验、打包或排查 DDE 桌面小组件插件（dde-shell / dde-plugin-manager 的 QML-only 插件）时使用。支持生成标准插件目录、metadata.json、main.qml、实例状态协议、settings.json 设置页、预览图、最小尺寸，以及 .tar.gz/.zip 插件包。用户提到桌面小组件、桌面插件、dde-plugin-manager、dde-shell、org.example.* widget、metadata.json、main.qml 或“帮我快速做一个小组件”时，优先使用本技能。
---

# DDE 桌面小组件插件创建

把一个用户想法快速落成一个可安装的 dde-plugin-manager 桌面小组件插件包。

## 什么时候使用

- 用户说“创建一个桌面小组件 / 桌面插件”
- 用户想修改现有插件的 metadata、QML 窗口行为、设置页或预览图
- 用户有一个已有的插件目录，需要校验或打包
- 用户询问 dde-plugin-manager 如何加载实例、如何处理位置/尺寸、如何显示卡片预览

如果用户只是问“怎么安装一个已有插件”，直接回答使用管理器的 **新插件** 按钮即可；
不需要生成代码。

## 插件包硬性约定

- `<插件Id>/` 目录中包含 `metadata.json` 和 `main.qml`。
- `metadata.json` 的 `Plugin.Id` 必须与目录名一致。
- `Id` 不能以 `org.deepin.ds.` 或 `org.deepin.dde.` 开头。
- `Category` 必须是 `DesktopWidget`，不能是 `DDE`。
- `Url` 指向 QML 入口文件（通常是 `main.qml`）。
- QML 根窗口声明 `hostManaged` / `hostState`，由 dde-shell 中的常驻宿主注入当前实例
  状态；没有这两个属性且没有旧实例参数时窗口必须隐藏。
- 宿主方式每 30 ms 左右应用 `hostState` 的 `x/y/width/height`；`x/y` 是中心点。
- 兼容旧 `dde-shell -p` 方式时，QML 可从 `Qt.application.arguments` 接收
  `dde-plugin-manager-instance=file://...json` 并读取状态文件。
- 拖动、缩放、编辑模式由 dde-plugin-manager 完成，QML 不写编辑逻辑。
- 显示型组件使用 `WindowTransparentForInput` + `LayerBackground`；
  按钮/开关/面板等交互型组件去掉该 flag，使用 `LayerButtom`。
- 宿主方式不需要 `QML_XHR_ALLOW_FILE_READ`；只有旧文件读取方式需要。

详细规范见 `references/DDE桌面小组件插件快速创建指南.md`。

## 创建流程

1. 先确认最少信息：
   - 插件 Id（例如 `org.example.weather`）
   - 显示名称
   - 要显示什么、是否可交互
   - 是否需要设置项、预览图
   - 输出目录
2. 如果没有给出 Id，使用 `org.example.<英文功能名>`，并与用户确认。
3. 用脚手架脚本生成基础目录（把 `<skill目录>` 替换为本技能安装目录，
   通常是 `~/.uos-ai/skills/dde-plugin-creator`）：

```bash
python3 <skill目录>/scripts/new_plugin.py \
  --id org.example.weather \
  --name "天气" \
  --out ./widgets \
  --interactive
```

   - 展示型组件省略 `--interactive`。
   - 需要设置页时加 `--settings`。
   - 不需要自动生成 `preview.svg` 时加 `--no-preview`。
   - 默认尺寸用 `--width`、`--height`、`--min-width`、`--min-height` 指定。
4. 在生成的 `main.qml` 上实现用户需求。优先保留以下逻辑不要破坏：
   - 实例参数解析
   - `loadPlacement()` 和 30 ms 定时器
   - `width`/`height` 应用
   - 无实例参数隐藏
   - `DWindow`、`DLayerShellWindow`、`StyledBehindWindowBlur`
5. 如用户需要设置页，修改 `settings.json` 和 QML 中对应的 `config` 读取路径。
6. 运行校验：

```bash
python3 <skill目录>/scripts/validate_plugin.py ./widgets/org.example.weather
```

7. 打包：

```bash
tar -czf org.example.weather-1.0.tar.gz -C ./widgets org.example.weather
```

8. 告诉用户：
   - 生成的目录和压缩包路径
   - 验证结果
   - 在 dde-plugin-manager 中点击“新插件”安装，再把卡片拖到桌面
   - 如果生成的是交互型组件，说明它使用 `LayerButtom` 接收点击

## 修改已有插件

- 先读取 `metadata.json`、`main.qml`、`settings.json`（如果存在）。
- 保留实例协议和 QML 的 `width`/`height` 应用逻辑。
- 修改后运行 `validate_plugin.py`。
- 不要依赖 X11/XEventMonitor；使用 DTK/Qt Quick 标准流程。
- 不要截图验证；使用 QML 测试、日志或窗口属性检查。

## 输出质量要求

- 生成的插件必须能通过 `validate_plugin.py`。
- 不写死绝对像素位置来做布局适配；使用 QtQuick Layouts、字体度量或比例。
- 颜色和文字优先使用 `D.DTK.palette`、`D.DTK.fontManager`。
- 交互型组件使用 `LayerButtom`；展示型使用 `LayerBackground`。
- 插件应能在没有管理器实例参数时保持隐藏。

## 参考

- `references/DDE桌面小组件插件快速创建指南.md`：完整字段、QML 实例协议、设置页、预览、打包、
  常见错误和示例插件说明。
- 系统文档：`/usr/share/doc/dde-plugin-manager/HELP.md`
- 示例插件：`org.example.dtkwidget`（时钟）、`org.example.dtkcontrols`（控件演示）
