// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "componentpackage.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

namespace {

QString recordsDirectory()
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    if (base.isEmpty())
        base = QDir::homePath() + QStringLiteral("/.config");
    const QString path = base + QStringLiteral("/dde-plugin-manager/packages");
    QDir().mkpath(path);
    return path;
}

QString recordFile(const QString &id)
{
    return QDir(recordsDirectory()).absoluteFilePath(id + QStringLiteral(".json"));
}

bool readRecord(const QString &path, ComponentPackage *package)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return false;

    const QJsonObject object = document.object();
    const QString id = object.value(QStringLiteral("id")).toString();
    const QString name = object.value(QStringLiteral("name")).toString();
    QStringList components;
    for (const QJsonValue &value : object.value(QStringLiteral("components")).toArray()) {
        const QString component = value.toString();
        if (!component.isEmpty())
            components.append(component);
    }
    if (id.isEmpty() || components.isEmpty())
        return false;

    package->id = id;
    package->name = name;
    package->components = components;
    return true;
}

} // namespace

QString ComponentPackages::directory()
{
    return recordsDirectory();
}

QList<ComponentPackage> ComponentPackages::loadAll()
{
    QList<ComponentPackage> result;
    const QDir dir(recordsDirectory());
    const QStringList files = dir.entryList(QStringList{QStringLiteral("*.json")},
                                            QDir::Files, QDir::Name);
    for (const QString &file : files) {
        ComponentPackage package;
        if (readRecord(dir.absoluteFilePath(file), &package))
            result.append(package);
    }
    return result;
}

bool ComponentPackages::assign(const QString &name, const QStringList &components, QString *error)
{
    QStringList uniqueComponents;
    for (const QString &component : components) {
        if (!component.isEmpty() && !uniqueComponents.contains(component))
            uniqueComponents.append(component);
    }

    // 新安装的组件从旧组件包里移出；避免一个插件同时属于两个包。
    removeContaining(uniqueComponents);

    if (uniqueComponents.size() < 2)
        return true;

    ComponentPackage package;
    package.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    package.name = name;
    package.components = uniqueComponents;

    QJsonArray componentArray;
    for (const QString &component : uniqueComponents)
        componentArray.append(component);
    QJsonObject object;
    object.insert(QStringLiteral("id"), package.id);
    object.insert(QStringLiteral("name"), package.name);
    object.insert(QStringLiteral("components"), componentArray);

    QSaveFile file(recordFile(package.id));
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = QStringLiteral("无法写入组件包记录：%1").arg(file.fileName());
        return false;
    }
    file.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        if (error)
            *error = QStringLiteral("无法保存组件包记录：%1").arg(file.fileName());
        return false;
    }
    return true;
}

void ComponentPackages::removeContaining(const QStringList &pluginIds)
{
    if (pluginIds.isEmpty())
        return;
    const QDir dir(recordsDirectory());
    for (const ComponentPackage &package : loadAll()) {
        bool overlaps = false;
        for (const QString &component : pluginIds) {
            if (package.components.contains(component)) {
                overlaps = true;
                break;
            }
        }
        if (overlaps)
            QFile::remove(dir.absoluteFilePath(package.id + QStringLiteral(".json")));
    }
}

bool ComponentPackages::findByComponent(const QString &pluginId, ComponentPackage *package)
{
    if (!package)
        return false;
    for (const ComponentPackage &candidate : loadAll()) {
        if (candidate.components.contains(pluginId)) {
            *package = candidate;
            return true;
        }
    }
    return false;
}
