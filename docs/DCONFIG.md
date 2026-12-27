# DConfig 说明

- 配置命名空间（与 dde-shell `AppletConfigManager` 一致）：
  - appid: `org.deepin.dde.shell`
  - resource: `org.deepin.dde.shell`
  - subpath: `/<pluginId>`（前导 `/` 必须保留）
  - key: `enable`（bool）
- 本程序在 C++ 中显式调用：
  ```cpp
  DConfig::create("org.deepin.dde.shell", "org.deepin.dde.shell", "/" + pluginId, item);
  ```
  不依赖进程环境 `DSG_APP_ID`（从应用菜单启动时启动器会把它设为桌面文件名，
  QML 的 `D.Config` 会因此失效；C++ 显式 appid 不受影响）。
- 开关：`DConfig::setValue("enable", value)`；外部修改通过 `valueChanged("enable")`
  同步到卡片状态。
- 仅对第三方桌面插件读写上述配置；`org.deepin.ds.*` / `org.deepin.dde.*` 系统 applet
  在扫描阶段即被过滤，不会出现在列表中，也不会被本程序修改。
