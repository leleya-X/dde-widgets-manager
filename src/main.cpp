// SPDX-FileCopyrightText: 2018 - 2022 UnionTech Software Technology Co., Ltd.
// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "mainwindow.h"
#include "constants.h"
#include "pluginmanager1adaptor.h"

#include <DApplication>
#include <DGuiApplicationHelper>
#include <DLog>
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QIcon>
#include <QTimer>
#include <unistd.h>

DWIDGET_USE_NAMESPACE
DGUI_USE_NAMESPACE
DCORE_USE_NAMESPACE

int main(int argc, char *argv[])
{
    DGuiApplicationHelper::setAttribute(DGuiApplicationHelper::UseInactiveColorGroup, false);
    DGuiApplicationHelper::setAttribute(DGuiApplicationHelper::ColorCompositing, true);

    DApplication *app = DApplication::globalApplication(argc, argv);
    app->setOrganizationName("deepin");
    app->setApplicationName("dde-plugin-manager");
    app->setApplicationDisplayName("DDE Widget Manager");
    app->setApplicationVersion("2.0.0");
    app->setWindowIcon(QIcon::fromTheme(QStringLiteral("dde-widgets-manager")));

    QCommandLineOption hiddenOption("hidden", "start without showing the panel");
    QCommandLineOption editOption("edit", "enter desktop widget edit mode");
    QCommandLineParser parser;
    parser.setApplicationDescription("DDE Widget Manager");
    parser.addVersionOption();
    parser.addHelpOption();
    parser.addOption(hiddenOption);
    parser.addOption(editOption);
    parser.process(*app);

    app->loadTranslator();

    if (!DGuiApplicationHelper::setSingleInstance(QStringLiteral("dde-plugin-manager_%1").arg(getuid()))) {
        // 已有实例：通过 D-Bus 让它从右侧弹出（对应剪切板由 dock 调用 Toggle/Show）
        QDBusInterface iface(DBusClipBoardService, DBusClipBoardPath,
                             QStringLiteral("org.deepin.dde.PluginManager1"),
                             QDBusConnection::sessionBus());
        if (iface.isValid()) {
            if (parser.isSet(editOption))
                iface.call(QStringLiteral("SetEditMode"), true);
            else if (!parser.isSet(hiddenOption))
                iface.call(QStringLiteral("Show"));
        }
        return 0;
    }

    DLogManager::registerConsoleAppender();
    DLogManager::registerFileAppender();
    DLogManager::registerJournalAppender();

    QDBusConnection connection = QDBusConnection::sessionBus();
    MainWindow w;
    PluginManager1Adaptor adapt(&w);
    if (!connection.registerService(DBusClipBoardService)) {
        qDebug() << "error:" << connection.lastError().message();
        exit(-1);
    }
    connection.registerObject(DBusClipBoardPath, &w);

    if (parser.isSet(editOption)) {
        QTimer::singleShot(0, &w, [&w]() {
            w.SetEditMode(true);
        });
    } else if (!parser.isSet(hiddenOption)) {
        w.showAni();
    }

    return app->exec();
}
