// SPDX-FileCopyrightText: 2018 - 2026 UnionTech Software Technology Co., Ltd.
// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "itemdata.h"
#include "constants.h"

#include <DConfig>
#include <QDebug>
#include <QPointer>

DCORE_USE_NAMESPACE

ItemData::ItemData(QObject *parent)
    : QObject(parent)
    , m_createTime(QDateTime::currentDateTime())
{
}

void ItemData::setConfig(Dtk::Core::DConfig *config)
{
    m_config = config;
    syncFromConfig();
}

void ItemData::syncFromConfig()
{
    if (!m_config || !m_config->isValid())
        return;

    const bool value = m_config->value(QStringLiteral("enable"), true).toBool();
    if (value == enabled)
        return;

    enabled = value;
    qInfo() << "ItemData" << id << "enable changed ->" << enabled;
    Q_EMIT enabledChanged(enabled);
}

void ItemData::setEnabled(bool value)
{
    if (value == enabled)
        return;

    if (m_config && m_config->isValid()) {
        // 与 dde-shell AppletConfigManager 使用同一配置源：
        // appid=org.deepin.dde.shell, resource=org.deepin.dde.shell, subpath=/<pluginId>
        m_config->setValue(QStringLiteral("enable"), value);
    }

    enabled = value;
    qInfo() << "ItemData" << id << "enable changed ->" << enabled;
    Q_EMIT enabledChanged(enabled);
}

QString ItemData::subTitle()
{
    if (!parentId.isEmpty())
        return QStringLiteral("父级: ") + parentId;
    return QStringLiteral("根面板 (Panel)");
}

QString ItemData::description() const
{
    QStringList lines;
    lines << (parentId.isEmpty() ? QStringLiteral("根面板 (Panel)")
                                 : QStringLiteral("父级: ") + parentId);
    lines << QStringLiteral("版本 %1 · %2")
                 .arg(version.isEmpty() ? QStringLiteral("-") : version)
                 .arg(category.isEmpty() ? QStringLiteral("dde-shell") : category);
    if (!path.isEmpty())
        lines << path;
    return lines.join(QLatin1Char('\n'));
}

QString ItemData::statusText() const
{
    QStringList parts;
    parts << (isRoot ? QStringLiteral("根面板") : QStringLiteral("Applet"));
    parts << (source == QLatin1String("user") ? QStringLiteral("用户") : QStringLiteral("系统"));
    parts << (enabled ? QStringLiteral("已启用") : QStringLiteral("已禁用"));
    return parts.join(QStringLiteral(" · "));
}
