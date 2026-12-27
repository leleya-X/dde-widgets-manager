// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef PLUGININSTALLER_H
#define PLUGININSTALLER_H

#include <QString>
#include <memory>

class QTemporaryDir;

struct PluginPackage
{
    QString id;
    QString version;
    QString name;
    QString url;
    QString sourceDir; // 含 metadata.json 的插件目录（压缩包时为临时解压目录内）
};

/*!
 * 标准 dde-shell 插件包安装：支持已解包目录、metadata.json/main.qml，
 * 以及 build-dist 生成的 .tar.gz/.tgz/.tar/.zip 包。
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
                        PluginPackage *package,
                        std::shared_ptr<QTemporaryDir> *tempOwner,
                        QString *error);
    static bool install(const PluginPackage &package, bool overwrite, QString *error);
};

#endif // PLUGININSTALLER_H
