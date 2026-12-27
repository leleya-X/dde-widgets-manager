# 界面与行为：对照 dde-clipboard 的实现

前端结构、尺寸与交互逻辑逐项对照 `dde-clipboard`（Gitee: deepin-community/dde-clipboard，
本机包版本 6.1.39，源码参考 6.2.1）：

| 项目 | dde-clipboard 源码 | 本插件实现 |
|---|---|---|
| 窗口类型 | `DBlurEffectWidget` + 主题圆角 + 1px 边框 | `D.DWindow`（blur/圆角=platformTheme.windowRadius/边框）+ `D.StyledBehindWindowBlur` |
| 窗口形态 | 右侧贴边全高面板：`WindowWidth=300`，锚点 Top/Right/Bottom，层 Overlay，`exclusiveZone=0`，上/右/下边距 `WindowMargin=10`（mainwindow.cpp `initUI`/`geometryChanged`） | `DLayerShellWindow` 同参数（已用 Wayland 调试验证：layer=3、anchor=11、margin=10/10/10/0、configure 300×屏高-20） |
| 内容边距 | mainLayout 下边距 10，spacing 0 | 同 |
| 标题栏 | 高 56，左右边距 20/10；标题 T3；右侧 IconButton 高 36、圆角 8、backOpacity 200（仅列表非空时显示） | 同 |
| 提示条 | `TipsWidget` 280×30 居中，圆角 6，Base alpha 60；标签 T7；下方间距 5；悬停显示关闭按钮 | 同（关闭按钮为 24×24 圆形） |
| 列表 | ListView 宽 300，卡片宽 `ItemWidth=280`，左侧偏移 `ItemMargin=10`，卡片下方间距 10 | 同 |
| 卡片 | `ItemWidget`：圆角 8；背景 Base alpha 80（常态）/200（悬停）；标题区高 36 且叠加 Base alpha 80；左右边距 10 | `PluginCard.qml` 同 |
| 卡片内容 | 内容区左右边距 `ContentMargin=21` 居中；状态栏高 30 居中 T8；名称 T4 | 内容显示父级/版本/分类/路径；状态栏显示类型·来源·启用状态 |
| 卡片高度 | 非文本条目 `ItemHeight=200` | 200 |
| 悬停 | 背景 alpha 80 → 200 | 同 |
| 弹出/隐藏 | 窗口默认隐藏，`showAni()/hideAni()`（`AnimationTime=300`）；`WindowDeactivate` → `hideAni()`；`DRegionMonitor` 点击窗外 → `hideAni()` | 启动时从右侧滑入（300ms）并 `requestActivate()`；窗口失活（`active=false`）后滑出并隐藏；再次启动时 `start-manager.sh` 结束旧实例重新弹出 |
| 提示条开关 | `DConfig org.deepin.dde.clipboard/showTipsWidget` 持久化 | 当前为会话内关闭（未新增 DSG 配置） |
| 占位 | 列表为空时居中显示提示（T8） | 无插件/清单读取失败时居中显示提示（T8） |

说明：dde-clipboard 的 `m_hasComposite` 恒为 false，实际 show/hide 为即时显示/隐藏；
本插件在 QML 中用 300ms 的 x 位移补上侧边滑入/滑出动画，时长与常量一致。

与剪切板的差异仅在卡片内容（插件卡片 vs 剪贴内容）和卡片右侧控件（启用开关 vs 删除按钮）。
