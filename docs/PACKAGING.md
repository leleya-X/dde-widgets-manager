# 打包说明

## 构建 deb

```bash
./scripts/build-deb.sh
# 输出: dist/dde-plugin-manager_<version>_<arch>.deb
```

- `debian/rules`：无 debhelper 依赖，直接 cmake 构建并安装到 staging
- `debian/control`：Build-Depends 为编译所需 Qt6/DTK6/dde-shell 开发包；
  运行依赖显式列出 libdde-shell / libdtk6* / libqt6*
- 安装内容：
  - `/usr/bin/dde-plugin-manager`
  - `/usr/share/applications/dde-plugin-manager.desktop`（Exec=/usr/bin/dde-plugin-manager）
  - `/etc/xdg/autostart/dde-plugin-manager-autostart.desktop`（Exec=... --hidden）
  - `/usr/share/doc/dde-plugin-manager/`

## 运行行为

- 应用菜单启动：首次显示右侧面板；已运行则调用 D-Bus
  `org.deepin.dde.PluginManager1.Show` 弹出
- 自启动：`--hidden` 仅驻留等待调用
