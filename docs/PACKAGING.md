# 打包与分发（Debian）

## 1. 构建 deb

```bash
# 推荐：一键构建（不依赖 debhelper / fakeroot）
./scripts/build-deb.sh
# 输出: dist/dde-plugin-manager_1.0.0_all.deb

# 或者标准 Debian 流程（使用 debian/ 元数据）
dpkg-buildpackage -b -us -uc
```

实现要点：
- `debian/rules` 为无 debhelper 的极简 Makefile（`build` / `install` / `binary` / `clean`）
- `debian/control` 中 `Rules-Requires-Root: no`，打包过程以普通用户运行，
  使用 `dpkg-deb --root-owner-group` 修正属主
- 版本号来自 `debian/changelog`（`dpkg-parsechangelog`）
- 二进制控制文件由 `dpkg-gencontrol` 生成

## 2. 包内容（Architecture: all）

| 路径 | 说明 |
|---|---|
| `/usr/share/dde-shell/org.example.pluginmanager/` | 插件包（metadata.json / main.qml / AppletRow.qml / Theme.js） |
| `/usr/libexec/dde-plugin-manager/scan_applets.py` | 插件扫描脚本 |
| `/usr/libexec/dde-plugin-manager/start-manager.sh` | 启动入口：设置 `DSG_APP_ID=org.deepin.dde.shell` 后启动面板 |
| `/usr/bin/dde-plugin-manager-scan` | 刷新清单的命令 |
| `/etc/xdg/autostart/org.example.pluginmanager.desktop` | 自启动（Exec 指向 start-manager.sh） |
| `/usr/share/applications/dde-plugin-manager.desktop` | 应用菜单入口 |
| `/usr/share/doc/dde-plugin-manager/` | README、copyright、changelog.Debian.gz |

维护者脚本：
- `postinst`：安装后自动执行扫描脚本，生成
  `/usr/share/dde-shell/org.example.pluginmanager/applets.json`
- `postrm`：无额外清理（`dpkg -r` 会删除包内文件）

依赖：`dde-shell (>= 6.0)`、`python3`。

## 3. 安装 / 卸载

```bash
sudo apt install ./dist/dde-plugin-manager_1.0.0_all.deb
# 或 sudo dpkg -i dist/dde-plugin-manager_1.0.0_all.deb

sudo dpkg -r dde-plugin-manager
```

安装后如系统中插件有变化，可手动刷新清单：

```bash
sudo dde-plugin-manager-scan
```

## 4. 说明

- 清单文件在系统安装时由 `postinst` 生成到只读的 `/usr/share/dde-shell/...`，
  因此“刷新”按钮只重读现有清单；重新扫描需执行 `dde-plugin-manager-scan`
- 启动入口必须显式设置 `DSG_APP_ID=org.deepin.dde.shell`：从应用菜单启动时 DDE 启动器
  会把它设为桌面文件名，导致 QML `D.Config` 全部失效（见 `docs/DCONFIG.md`）
- 窗口行为对照 dde-clipboard：右侧全高面板、失活自动隐藏、再次启动重新弹出（见 `docs/DESIGN.md`）