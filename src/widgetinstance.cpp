// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "widgetinstance.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>
#include <QUrl>

namespace WidgetInstances {

QString directory()
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    if (base.isEmpty())
        base = QDir::homePath() + QStringLiteral("/.config");
    const QString path = base + QStringLiteral("/dde-plugin-manager/instances");
    QDir().mkpath(path);
    return path;
}

QList<WidgetInstance> loadAll()
{
    QList<WidgetInstance> result;
    const QDir instancesDir(directory());
    const QStringList files = instancesDir.entryList(QStringList{QStringLiteral("*.json")},
                                                    QDir::Files, QDir::Name);
    for (const QString &fileName : files) {
        QFile file(instancesDir.absoluteFilePath(fileName));
        if (!file.open(QIODevice::ReadOnly))
            continue;
        QJsonParseError error;
        const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
        file.close();
        if (error.error != QJsonParseError::NoError || !doc.isObject())
            continue;

        const QJsonObject obj = doc.object();
        const QString pluginId = obj.value(QStringLiteral("pluginId")).toString();
        const QJsonValue xValue = obj.value(QStringLiteral("x"));
        const QJsonValue yValue = obj.value(QStringLiteral("y"));
        const QJsonValue wValue = obj.value(QStringLiteral("width"));
        const QJsonValue hValue = obj.value(QStringLiteral("height"));
        if (pluginId.isEmpty() || !xValue.isDouble() || !yValue.isDouble()
                || !wValue.isDouble() || !hValue.isDouble()) {
            qWarning() << "skip invalid widget instance file:" << file.fileName();
            continue;
        }
        const int width = wValue.toInt();
        const int height = hValue.toInt();
        if (width <= 0 || height <= 0)
            continue;

        WidgetInstance instance;
        instance.id = obj.value(QStringLiteral("id")).toString();
        if (instance.id.isEmpty())
            instance.id = QFileInfo(file).completeBaseName();
        instance.pluginId = pluginId;
        instance.stateFile = file.fileName();
        const double x = xValue.toDouble();
        const double y = yValue.toDouble();
        instance.rect = QRect(qRound(x - width / 2.0),
                              qRound(y - height / 2.0),
                              width, height);
        result.append(instance);
    }
    return result;
}

WidgetInstance create(const QString &pluginId, const QPoint &center, const QSize &size)
{
    WidgetInstance instance;
    if (pluginId.isEmpty() || size.width() <= 0 || size.height() <= 0)
        return instance;

    const QString dir = directory();
    if (dir.isEmpty())
        return instance;

    instance.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    instance.pluginId = pluginId;
    instance.stateFile = QDir(dir).absoluteFilePath(instance.id + QStringLiteral(".json"));

    QJsonObject obj;
    obj.insert(QStringLiteral("version"), 1);
    obj.insert(QStringLiteral("id"), instance.id);
    obj.insert(QStringLiteral("pluginId"), pluginId);
    obj.insert(QStringLiteral("x"), center.x());
    obj.insert(QStringLiteral("y"), center.y());
    obj.insert(QStringLiteral("width"), size.width());
    obj.insert(QStringLiteral("height"), size.height());
    obj.insert(QStringLiteral("config"), QJsonObject());

    QSaveFile file(instance.stateFile);
    if (!file.open(QIODevice::WriteOnly)) {
        qWarning() << "cannot create widget instance file:" << instance.stateFile << file.errorString();
        return WidgetInstance();
    }
    file.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    if (!file.commit()) {
        qWarning() << "cannot commit widget instance file:" << instance.stateFile << file.errorString();
        return WidgetInstance();
    }

    instance.rect = QRect(qRound(center.x() - size.width() / 2.0),
                          qRound(center.y() - size.height() / 2.0),
                          size.width(), size.height());
    return instance;
}

bool remove(const WidgetInstance &instance)
{
    if (!QFileInfo::exists(instance.stateFile))
        return true;
    return QFile::remove(instance.stateFile);
}

QString processArgument(const WidgetInstance &instance)
{
    return argumentPrefix() + QUrl::fromLocalFile(instance.stateFile).toString();
}

bool writeCenter(const QString &stateFile, const QPointF &center)
{
    QJsonObject obj;
    QFile in(stateFile);
    if (in.open(QIODevice::ReadOnly)) {
        obj = QJsonDocument::fromJson(in.readAll()).object();
        in.close();
    }
    // 旧版单实例协议曾把编辑模式开关写在位置文件里，现在由管理器接管
    obj.remove(QStringLiteral("editMode"));
    obj.insert(QStringLiteral("x"), center.x());
    obj.insert(QStringLiteral("y"), center.y());

    QSaveFile out(stateFile);
    if (!out.open(QIODevice::WriteOnly))
        return false;
    out.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    return out.commit();
}

bool writeGeometry(const QString &stateFile, const QRect &rect)
{
    QJsonObject obj;
    QFile in(stateFile);
    if (in.open(QIODevice::ReadOnly)) {
        obj = QJsonDocument::fromJson(in.readAll()).object();
        in.close();
    }
    obj.remove(QStringLiteral("editMode"));
    obj.insert(QStringLiteral("x"), rect.x() + rect.width() / 2.0);
    obj.insert(QStringLiteral("y"), rect.y() + rect.height() / 2.0);
    obj.insert(QStringLiteral("width"), rect.width());
    obj.insert(QStringLiteral("height"), rect.height());

    QSaveFile out(stateFile);
    if (!out.open(QIODevice::WriteOnly))
        return false;
    out.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    return out.commit();
}

QJsonObject config(const QString &stateFile)
{
    QFile file(stateFile);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object()
            .value(QStringLiteral("config")).toObject();
}

bool writeConfig(const QString &stateFile, const QJsonObject &config)
{
    QJsonObject obj;
    QFile in(stateFile);
    if (in.open(QIODevice::ReadOnly)) {
        obj = QJsonDocument::fromJson(in.readAll()).object();
        in.close();
    }
    obj.insert(QStringLiteral("config"), config);

    QSaveFile out(stateFile);
    if (!out.open(QIODevice::WriteOnly))
        return false;
    out.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    return out.commit();
}

} // namespace WidgetInstances
