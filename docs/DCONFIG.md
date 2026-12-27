# DConfig 集成说明（实测）

## 1. dde-shell 的 applet 启用配置

dde-shell 的 `AppletConfigManager::ensureAppletConfigs()` 为每个 applet 创建设置：

- appid: `org.deepin.dde.shell`
- resource: `org.deepin.dde.shell`（DSG 文件：`/usr/share/dsg/configs/org.deepin.dde.shell/org.deepin.dde.shell.json`）
- subpath: `/<pluginId>`（例如 `/org.deepin.ds.dock.showdesktop`）
- key: `enable`（bool，默认 true）

`org.deepin.dde.shell.json` 中 `enable` 的描述：
"Enable or disable the dde-shell applet selected by the DConfig subpath."

## 2. QML 中使用 D.Config（DTK declarative）

`import org.deepin.dtk 1.0 as D` 提供 `D.Config`（C++ 类 DConfigWrapper）：

```qml
D.Config {
    id: cfg
    name: "org.deepin.dde.shell"        // resource
    subpath: "/" + pluginId             // 必须带前导 "/"
}
// cfg.enable 读写，支持属性变更通知
```

实测：
- `cfg.enable` 读取正确（true）
- `cfg.enable = false` 写入成功并持久化（`dde-dconfig` 读取同样为 false）
- 恢复：`dde-dconfig set -a org.deepin.dde.shell -r org.deepin.dde.shell -s /org.example.cfgtest -k enable -v true`

appid 由当前进程名决定（dde-shell 进程为 `org.deepin.dde.shell`），
因此 QML 中不需要也不能单独指定 appid。

## 3. subpath 前导斜杠的坑

实测 `subpath` 不带前导 `/` 时，dde-config-daemon 返回：

```
Can't load resource: /org.deepin.dde.shellorg.deepin.ds.dock.showdesktop, for the appid:[org.deepin.dde.shell]
```

加前导斜杠 `/org.deepin.ds.dock.showdesktop` 后正常。`dde-dconfig` CLI 同样如此：

```bash
dde-dconfig get -a org.deepin.dde.shell -r org.deepin.dde.shell \
  -s /org.deepin.ds.dock.showdesktop -k enable
# true
```

## 4. 底层 D-Bus（system bus）

- 服务：`org.desktopspec.ConfigManager`，根对象路径 `/`
- `acquireManagerV2(uid, appid, resource, subpath)` 返回 manager 对象路径，
  例如 `/org_deepin_dde_shell/org_deepin_dde_shell/org_deepin_ds_dock_showdesktop/1000`
- 方法：`value(key)`、`setValue(key, variant)`、`reset(key)` 等
- 对象路径规则：`.` → `_`，`-` → `_2d`

## 5. 注意

- `D.Config` 初始化时 DTK 会打印 `name is keyword for Config. false` 等内部告警，无害
- 本地 JSON 读取受 Qt6 限制：需在进程环境设置 `QML_XHR_ALLOW_FILE_READ=1`
  （本仓库的 `run-demo.sh`、`install.sh` 已处理）
- 写 `enable` 会立即影响 dde-shell 的 applet 加载（需重启对应 dde-shell 进程或由
  系统按配置应用）；根面板禁用可能导致桌面不可用，因此界面中做了保护