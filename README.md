# dde-plugin-manager

基于 **DTK + HIG + deepin 行云规范** 的 DDE 插件（dde-shell Applet）管理器。
界面与交互对照系统剪切板 `dde-clipboard`：右侧贴边全高毛玻璃面板、标题栏、提示条、
280×200 卡片列表；仅卡片内容换为插件信息与启用开关。通过 **DConfig** 读写 applet 启用状态。
QML-only dde-shell 面板插件，**无需编译**。

## 功能

- 扫描 dde-shell 插件包目录，生成 `applets.json` 清单
- 右侧弹出面板（`LayerOverlay`，Top/Right/Bottom 锚定，宽 300，边距 10）
- 标题栏（高 56，T3 标题 + 36px 刷新按钮）
- 提示条（280×30，可关闭）
- 插件卡片（280×200，圆角 8，悬停 alpha 80→200）：插件 ID、父级、版本、分类、路径、
  类型/来源/启用状态；右侧开关读写 DConfig `enable`
- 窗口失活（点击其他窗口/桌面）自动从右侧滑出隐藏；再次从应用菜单启动会重新弹出
- 根面板（desktop/dock）显示“受保护”，不可关闭

## 目录结构

```
.
├── org.example.pluginmanager/
│   ├── metadata.json       # dde-shell 插件元数据（ContainmentType: Panel）
│   ├── main.qml            # 面板窗口（标题栏/提示条/列表/滑入滑出）
│   ├── PluginCard.qml      # 插件卡片（对照 dde-clipboard ItemWidget）
│   ├── IconButton.qml      # 文字按钮（对照 dde-clipboard IconButton）
│   ├── Theme.js            # 尺寸/透明度常量（对照 dde-clipboard constants.h）
│   └── applets.json        # 扫描脚本生成的清单（gitignore）
├── debian/                 # Debian 打包元数据
├── scripts/
│   ├── scan_applets.py     # 扫描 dde-shell 插件包 → applets.json
│   ├── start-manager.sh    # 设置 DSG_APP_ID 并启动面板（菜单/自启动入口）
│   ├── run-demo.sh         # 开发期运行
│   ├── install.sh          # 用户级安装
│   └── build-deb.sh        # 构建 .deb 到 dist/
├── docs/
│   ├── DESIGN.md           # 与 dde-clipboard 的逐项对照
│   ├── DCONFIG.md          # DConfig 集成与 DSG_APP_ID 说明
│   └── PACKAGING.md        # deb 打包说明
└── LICENSE (MIT)
```

## 快速开始

依赖：Deepin 27（dde-shell 6.x / treeland）、python3、Qt6 QML 运行时、DTK6 运行时。

```bash
# 开发期直接运行（内部调用 start-manager.sh）
./scripts/run-demo.sh

# 用户级安装（~/.local/share/dde-shell + 自启动 + 应用菜单）
./scripts/install.sh

# 构建 deb（dist/dde-plugin-manager_<version>_all.deb）
./scripts/build-deb.sh
```

## 关键修复：开关为什么不生效

DConfig 的 appid 取进程环境变量 `DSG_APP_ID`。dde-shell 启动时只在变量未设置时才写入
`org.deepin.dde.shell`；而从 DDE 应用菜单启动时，启动器会把 `DSG_APP_ID` 设为桌面文件名
（`dde-plugin-manager`），导致 QML 里所有 `D.Config` 指向错误命名空间、全部无效。
`scripts/start-manager.sh`（以及 deb 的 desktop 入口）显式设置
`DSG_APP_ID=org.deepin.dde.shell`，修复后读写均正常。详见 `docs/DCONFIG.md`。

## 已知限制

- 本地 JSON 读取需要 `QML_XHR_ALLOW_FILE_READ=1`（启动脚本已设置）
- 界面“刷新”仅重读 `applets.json`；重新扫描目录请执行 `scan_applets.py`
- 不支持增删插件包，仅管理启用状态；根面板界面中受保护
- 提示条关闭状态未持久化（剪切板用自身 DConfig 持久化）

## License

MIT