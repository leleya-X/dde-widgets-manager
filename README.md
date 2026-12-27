# dde-plugin-manager

基于 **DTK + HIG + deepin 行云规范** 的 DDE 插件（dde-shell Applet）管理器，
通过 **DConfig** 读写 applet 启用状态。以 dde-shell QML-only 面板插件实现，**无需编译**。

## 功能

- 扫描 dde-shell 插件包目录（用户级 + 系统级），生成 `applets.json` 清单
- 以 DTK 风格浮窗列出全部 applet：ID、父级、版本、来源（用户/系统）、是否根面板
- 每个 applet 一个开关：读写 DConfig `enable` 键（与 dde-shell 的 AppletConfigManager 同源）
- 支持搜索过滤、手动刷新、根面板保护
- 跟随系统深浅色主题（DTK palette / ApplicationHelper）

## 目录结构

```
.
├── org.example.pluginmanager/
│   ├── metadata.json       # dde-shell 插件元数据（ContainmentType: Panel）
│   ├── main.qml            # 管理器主界面
│   ├── AppletRow.qml       # 单条 applet 行 + D.Config 绑定
│   ├── Theme.js            # HIG/行云设计令牌（间距/圆角/字阶/动效）
│   └── applets.json        # 由脚本生成的清单（gitignore）
├── debian/                 # Debian 打包元数据（control/rules/postinst/copyright/...）
├── scripts/
│   ├── scan_applets.py     # 扫描 dde-shell 插件包 → applets.json
│   ├── run-demo.sh         # 开发期直接运行
│   ├── install.sh          # 用户级安装到 ~/.local/share/dde-shell + 自启动
│   └── build-deb.sh        # 构建 .deb 到 dist/
├── docs/
│   ├── DESIGN.md           # HIG / 行云规范落地说明
│   ├── DCONFIG.md          # DConfig 集成细节与实测结论
│   └── PACKAGING.md        # deb 打包与分发说明
└── LICENSE (MIT)
```

## 快速开始

依赖：Deepin 27（dde-shell 6.x / treeland）、python3、Qt6 QML 运行时、DTK6 运行时。

```bash
# 1. 生成插件清单
python3 scripts/scan_applets.py

# 2. 运行（脚本会设置 QML_XHR_ALLOW_FILE_READ=1 以允许 QML 读取本地清单）
./scripts/run-demo.sh

# 3. 可选：安装到用户目录并写自启动
./scripts/install.sh

# 4. 打包为 deb（输出到 dist/）
./scripts/build-deb.sh
```

## DConfig 集成（核心）

- 命名空间：`appid=org.deepin.dde.shell`，`resource=org.deepin.dde.shell`，
  `subpath=/<pluginId>`（**前导斜杠不能省**，否则 dde-config-daemon 报
  `Can't load resource`）
- 键：`enable`（bool）。QML 中直接用 `D.Config`：

```qml
D.Config {
    id: cfg
    name: "org.deepin.dde.shell"
    subpath: "/" + row.pluginId
}
D.Switch {
    checked: cfg.enable
    onToggled: cfg.enable = checked
}
```

- 已实测：读取、写入、通过 `dde-dconfig` 恢复均正常，详见 `docs/DCONFIG.md`

## 已知限制

- QML 读取 `applets.json` 需要 `QML_XHR_ALLOW_FILE_READ=1`（Qt6 默认禁止本地文件 XHR）
- 清单扫描依赖外部脚本，界面中的“刷新”只重新读取已有清单，不重新扫描目录
- 不支持增删插件包，仅管理启用状态；根面板（desktop/dock）界面中受保护不可关闭
- DTK 的 `D.Config` 初始化会打印 `name is keyword for Config. false` 等内部调试级告警，无害

## 路线图

- [ ] 自研 DConfig 配置项（排序、是否显示系统插件）——需系统级 DSG 配置支持
- [ ] 设置页：偏好项（排序、过滤）持久化
- [ ] 点击跳转到插件源码/目录

## License

MIT