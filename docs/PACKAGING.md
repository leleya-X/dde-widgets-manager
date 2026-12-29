# 打包说明

## 构建 deb

```bash
./scripts/build-deb.sh
# 输出: dist/dde-widgets-manager_<version>_<arch>.deb
```

- `debian/rules`：无 debhelper 依赖，直接 cmake 构建并安装到 staging
- `debian/control`：Build-Depends 为编译所需 Qt6/DTK6/dde-shell 开发包；
  运行依赖显式列出 libdde-shell / libdtk6* / libqt6*；`Recommends: deepin-manual`
  用于 Deepin 帮助查看器，`Suggests: uos-ai` 表示小U同学技能的目标应用
- 安装内容：
  - `/usr/bin/dde-plugin-manager`
  - `/usr/share/applications/dde-plugin-manager.desktop`（Exec=/usr/bin/dde-plugin-manager）
  - `/usr/share/icons/hicolor/scalable/apps/dde-widgets-manager.svg`
  - `/etc/xdg/autostart/dde-plugin-manager-autostart.desktop`（Exec=... --hidden）
  - `/usr/share/doc/dde-widgets-manager/`
  - `/usr/share/deepin-manual/manual-assets/application/dde-plugin-manager/`
    （Deepin 帮助格式的《小组件管理器》手册）
  - `/usr/lib/uos-ai-assistant/skills-default/dde-plugin-creator/`
    （小U同学的系统默认技能，所有用户可用）

小U同学的系统默认技能目录是 `/usr/lib/uos-ai-assistant/skills-default/`。deb 把
`dde-plugin-creator` 技能安装到这里，安装时由 dpkg 直接展开，所有用户的小U同学
都会发现它，不需要再运行用户级安装脚本。用户可以用
`~/.uos-ai/skills/<技能名>/` 中的同名技能覆盖系统默认技能。

AI知识库是按用户保存的数据，deb 不做自动导入。需要时在对应用户的终端运行
`./integrations/uos-ai/install.sh --kb-only`，或在小U同学中手动添加
`/usr/lib/uos-ai-assistant/skills-default/dde-plugin-creator/references/DDE桌面小组件插件快速创建指南.md`。

## 小U技能 .skill 包

不通过 deb 分发时，可以生成 UOS AI 可直接导入的 `.skill` 包：

```bash
./integrations/uos-ai/make-package.sh
# 默认输出到仓库上一级目录（工作空间）：dde-plugin-creator.skill
```

格式与 UOS AI 自带 `skill-creator` 的 `package_skill.py` 一致：ZIP 容器，顶层
目录为 `dde-plugin-creator/`，内含 `SKILL.md`、`references/`、`scripts/` 和
`LICENSE`。在小U同学的 **设置 → 智能体 Skills → 导入 Skill** 中选择该文件。

## 运行行为

- 应用菜单启动：首次显示右侧面板；已运行则调用 D-Bus
  `org.deepin.dde.PluginManager1.Show` 弹出
- 自启动：`--hidden` 仅驻留等待调用
- 在管理器界面按 F1，通过 DTK 的 `handleHelpAction()` 打开 Deepin 帮助中的
  《小组件管理器》手册；手册源文件在仓库 `manual/` 目录。
