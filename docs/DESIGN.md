# 设计说明（基于 dde-clipboard 改造）

本项目的界面与交互不是重新设计的，而是直接复用 `dde-clipboard`（Gitee:
deepin-community/dde-clipboard）源码后做最小改动：

- 窗口：`DBlurEffectWidget` + 层壳（Top/Right/Bottom、LayerOverlay、边距 10、宽 300）
  —— `MainWindow::initUI()/geometryChanged()`
- 显示/隐藏：`showAni()/hideAni()`、`WindowDeactivate` 隐藏、`DRegionMonitor` 点击窗外隐藏
  —— `MainWindow::event()/registerMonitor()`
- 列表：`ListView` + `ItemDelegate`，卡片宽 280、高 200、下方间距 10
- 卡片：`ItemWidget::initUI()/paintEvent()` 的圆角 8、标题区 36、预览区左右边距 21、
  Base alpha 80/200
- 提示条：`TipsWidget` 280×30 圆角 6、Base alpha 60
- 按钮：`IconButton` 文字按钮（卡片卸载 / 新插件 / 编辑模式 / 提示条关闭）

改动点：
1. `PluginModel` 替换 `ClipboardModel`：扫描 dde-shell 包目录并过滤 `org.deepin.ds.*`、
   `org.deepin.dde.*` 系统 applet，只保留第三方桌面插件
2. `ItemData` 字段替换为插件元数据；通过 `Dtk::Core::DConfig` 显式读写
   `org.deepin.dde.shell / org.deepin.dde.shell / /<pluginId> / enable`
3. `ItemWidget` 内容区由插件预览图替换（`metadata.Preview` 或包内 `preview.*` 自动发现），
   不再显示描述文字和底部“拖动到桌面放置”提示；左上角为卸载按钮
4. `MainWindow` 标题改为“插件管理器”，原清除按钮改为“新插件”（文件选择器安装标准
   插件包；不再提供单独刷新按钮），提示条文案改为插件提示，标题栏“编辑模式”在
   非空时显示
5. `main.cpp`：应用名 `dde-plugin-manager`；首个实例显示面板，后续启动通过 D-Bus
   `org.deepin.dde.PluginManager1.Show` 弹出；`--hidden` 供自启动使用
6. 标题栏原“刷新”按钮改为“新插件”（`PluginInstaller` 选择标准插件包并安装到
   用户目录）；卡片左上角增加“卸载”，组件包归属记录在
   `~/.config/dde-plugin-manager/packages/`
7. 额外构建一个 dde-file-manager 扩展库 `libdde-plugin-manager-dfm-extension.so`
   （`src/dfmextension.cpp`），安装到文件管理器扩展目录。桌面空白处右键菜单的
   “编辑小组件”（无图标）会启动或显示 `dde-plugin-manager` 主界面
8. 编辑模式每个实例增加“配置<组件名>”入口，设置界面使用 DTK
   `DSettingsDialog`，读取插件目录 `settings.json`（DTK DSettings JSON），把值
   写入该实例状态文件的 `config` 嵌套对象；插件 QML 读取并应用。入口自身使用
   与右上角 X 按钮相同的编辑层子控件层级；外框只按顶部“完成”工具条的面板配色/
   透明度/圆角绘制，不创建悬浮窗口、不开启窗口模糊。内部仍是原来的
   `DCommandLinkButton`，设置窗口直接使用 DTK 标准对话框及标配控件，不自定义
   设置控件或替换其按钮文案
9. 编辑模式支持调整组件尺寸：拖动四边/四角改外框，右下角绘制尺寸柄，状态文件
   同步写 `x`/`y`（中心）与 `width`/`height`；最小尺寸取 metadata 的
   `MinWidth`/`MinHeight`（缺省为默认尺寸的一半），上限为当前屏幕。插件 QML
   读取状态文件的 `width`/`height` 应用实际窗口大小
