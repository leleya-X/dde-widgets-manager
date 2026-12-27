# 打包说明

## 构建 deb

```bash
./scripts/build-deb.sh
# 输出: dist/dde-plugin-manager_<version>_<arch>.deb
```

- `debian/rules`：无 debhelper 依赖，直接 cmake 构建并安装到 staging
- `debian/control`：Build-Depends 为编译所需 Qt6/DTK6/dde-shell 开发包；
  运行依赖显式列出 libdde-shell / libdtk6* / libqt6*；`Recommends: deepin-manual`
  用于 Deepin 帮助查看器
- 安装内容：
  - `/usr/bin/dde-plugin-manager`
  - `/usr/share/applications/dde-plugin-manager.desktop`（Exec=/usr/bin/dde-plugin-manager）
  - `/etc/xdg/autostart/dde-plugin-manager-autostart.desktop`（Exec=... --hidden）
  - `/usr/share/doc/dde-plugin-manager/`
  - `/usr/share/deepin-manual/manual-assets/application/dde-plugin-manager/`
    （Deepin 帮助格式的《插件管理器》手册）

小U同学（UOS AI）的技能与知识库**不包含在 deb 内**：它们必须安装到用户目录
`~/.uos-ai/skills/`，并在用户登录会话中通过 D-Bus 导入小U的 AI知识库。仓库中
`integrations/uos-ai/install.sh` 负责这两步，安装后用
`~/.local/share/deepin/deepin-ai-daemon/embedding/uos-ai-assistant/Docs/` 中的
快速创建指南确认导入结果。

## 运行行为

- 应用菜单启动：首次显示右侧面板；已运行则调用 D-Bus
  `org.deepin.dde.PluginManager1.Show` 弹出
- 自启动：`--hidden` 仅驻留等待调用
- 在管理器界面按 F1，通过 DTK 的 `handleHelpAction()` 打开 Deepin 帮助中的
  《插件管理器》手册；手册源文件在仓库 `manual/` 目录。
