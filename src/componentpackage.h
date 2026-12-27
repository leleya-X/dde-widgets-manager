// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef COMPONENTPACKAGE_H
#define COMPONENTPACKAGE_H

#include <QList>
#include <QString>
#include <QStringList>

/*!
 * 一个已安装的组件包（例如包含多个小组件插件的压缩包）。
 * 成员只在管理器的用户安装目录中；卸载任意成员时需要一起删除。
 */
struct ComponentPackage
{
    QString id;
    QString name;
    QStringList components; // plugin ids
};

namespace ComponentPackages {

QString directory();
QList<ComponentPackage> loadAll();

// 用新的组件列表替换所有与这些组件重叠的旧包记录；组件数 < 2 时不创建记录。
bool assign(const QString &name, const QStringList &components, QString *error);

// 删除包含任一给定组件 ID 的包记录。
void removeContaining(const QStringList &pluginIds);

// 查找包含给定组件 ID 的组件包。
bool findByComponent(const QString &pluginId, ComponentPackage *package);

} // namespace ComponentPackages

#endif // COMPONENTPACKAGE_H
