// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef WIDGETSHOST_H
#define WIDGETSHOST_H

#include <QHash>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVariantMap>

#include "applet.h"

class QTimer;

struct WidgetPackage
{
    QString pluginId;
    QString packageDir;
    QString qmlPath;
    qint64 qmlModified = 0;
};

/*!
 * 常驻在 dde-shell 进程中的桌面组件宿主。
 *
 * 管理器只维护组件包和实例状态文件；这个 Applet 读取实例文件，并通过
 * DPluginLoader/DApplet/DQmlEngine 创建实际的组件实例。
 */
class WidgetsHost : public ds::DApplet
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.deepin.dde.WidgetsHost1")

public:
    explicit WidgetsHost(QObject *parent = nullptr);
    ~WidgetsHost() override;

    bool init() override;

public slots:
    QStringList listHosted() const;

private:
    struct HostedWidget
    {
        QPointer<ds::DApplet> applet;
        QPointer<QObject> root;
        QString pluginId;
        QString packageDir;
        QString qmlPath;
        qint64 qmlModified = 0;
        QVariantMap state;
        bool rootReady = false;
    };

    void scanInstances();
    void refreshPackages();
    void removeHosted(const QString &instanceId);
    void discardHosted(HostedWidget *hosted);
    void createHosted(const QString &instanceId,
                      const QVariantMap &state,
                      const WidgetPackage &package);
    void applyState(HostedWidget *hosted, const QVariantMap &state);

    QHash<QString, WidgetPackage> m_packages;
    QHash<QString, HostedWidget *> m_hosted;
    QString m_instancesDir;
    QTimer *m_timer = nullptr;
    int m_ticks = 0;
};

#endif // WIDGETSHOST_H
