# DConfig 集成说明（实测）

## 1. dde-shell 的 applet 启用配置

dde-shell 源码 `shell/appletconfigmanager.cpp`：
- appid: `org.deepin.dde.shell`
- resource: `org.deepin.dde.shell`
- subpath: `/<pluginId>`（`QLatin1Char('/') + pluginId`）
- key: `enable`（bool，默认 true）

DSG 文件：`/usr/share/dsg/configs/org.deepin.dde.shell/org.deepin.dde.shell.json`

## 2. 关键：DSG_APP_ID 环境变量

`DConfigWrapper`（QML `D.Config`）调用 `DConfig(name, subpath)`，appid 取进程的
`DSG_APP_ID` / applicationName。dde-shell 的 `shell/main.cpp` 开头：

```cpp
setenv("DSG_APP_ID", "org.deepin.dde.shell", 0);   // 已存在则不覆盖
```

从 DDE 应用菜单（app-launch-helper → systemd 临时单元）启动时，启动器把
`DSG_APP_ID` 设为桌面文件名 `dde-plugin-manager`，导致：

```
DConfig is invalid of appid=dde-plugin-manager name=org.deepin.dde.shell subpath=/org.deepin.ds.dock.showdesktop
```

所有开关读写无效。修复方式：在启动入口（`scripts/start-manager.sh`、deb 的
desktop/autostart 文件）显式 `DSG_APP_ID=org.deepin.dde.shell`。
QML 中无法修改 appid（`D.Config` 无 appid 属性，已实测）。

## 3. QML 中的 D.Config

```qml
D.Config {
    id: cfg
    name: "org.deepin.dde.shell"        // resource
    subpath: "/" + pluginId             // 前导 "/" 必须保留
}
D.Switch {
    checked: cfg.enable
    onToggled: cfg.enable = checked
}
```

- `cfg.enable` 读取、写入、属性通知均实测通过（写入后 `dde-dconfig get` 一致）
- `subpath` 不带前导 `/` 时 dde-config-daemon 报
  `Can't load resource: /org.deepin.dde.shellorg.deepin...`
- `D.Config` 初始化时 DTK 会打印 `name is keyword for Config. false` 等内部告警，无害

## 4. 开关生效路径（dde-shell 源码）

- `AppletConfigManager` 监听 `DConfig::valueChanged` → `setAppletEnabled()` →
  发出 `appletEnabledChanged(pluginId, enabled)`
- 各 dde-shell 进程的 `AppletManager` 收到信号后：通过 `loaderForPlugin()` 沿
  `parentPlugin` 找到根面板的 `DAppletLoader`，`enabled` 时 `exec()` 加载，
  `enabled=false` 时 `remove(pluginId)` 卸载
- 实测：切换 `org.deepin.ds.dock.showdesktop` 时，承载 dock 的
  `dde-shell@DDE.service` 进程实时处理生效；`dde-shell -p org.deepin.ds.desktop`
  进程因不拥有 dock loader 会打印一条
  `Unable to find the loader for applet` 警告，属正常现象

## 5. 底层 D-Bus（system bus）

- 服务：`org.desktopspec.ConfigManager`，根对象路径 `/`
- `acquireManagerV2(uid, appid, resource, subpath)` → manager 对象路径
- 方法：`value(key)`、`setValue(key, variant)`、`reset(key)`；信号：`valueChanged(key)`

命令行工具：

```bash
dde-dconfig get -a org.deepin.dde.shell -r org.deepin.dde.shell \
  -s /org.deepin.ds.dock.showdesktop -k enable
dde-dconfig set -a org.deepin.dde.shell -r org.deepin.dde.shell \
  -s /org.deepin.ds.dock.showdesktop -k enable -v false
```
