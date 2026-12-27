// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef PLUGININSTALLER_H
#define PLUGININSTALLER_H

#include <QList>
#include <QString>
#include <memory>

class QTemporaryDir;

struct PluginComponent
{
    QString id;
    QString version;
    QString name;
    QString url;
    QString sourceDir; // 含 metadata.json 的插件目录（压缩包时为临时解压目录内）
};

struct PluginInstallPlan
{
    QList<PluginComponent> components;
    QString packageName; // 多组件压缩包的显示名；单组件为空
    std::shared_ptr<QTemporaryDir> tempOwner;

    bool isComponentPackage() const { return components.size() > 1; }
};

/*!
 * 标准 dde-shell 插件包安装：支持已解包目录、metadata.json/main.qml，
 * 以及 build-dist 生成的 .tar.gz/.tgz/.tar/.zip 包。一个压缩包里可以有
 * 多个标准插件目录，它们会作为一个组件包一起安装（包名取压缩包文件名）。
 *
 * 只写入当前用户的 ~/.local/share/dde-shell/<Plugin.Id>/，不写插件自启动；
 * 插件实例的生命周期仍由 dde-plugin-manager 管理。
 */
class PluginInstaller
{
public:
    static QString userPluginRoot();
    static QString targetDir(const QString &pluginId);
    static bool inspect(const QString &selectedPath,
                        PluginInstallPlan *plan,
                        QString *error);
    static bool install(const PluginInstallPlan &plan, bool overwrite, QString *error);
};

#endif // PLUGININSTALLER_H
