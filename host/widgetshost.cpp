// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "widgetshost.h"

#include "pluginloader.h"
#include "pluginfactory.h"
#include "qmlengine.h"

#include <QDir>
#include <QDBusConnection>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QStandardPaths>
#include <QTimer>

namespace {

constexpr auto kPackageRefreshTicks = 20;

QStringList packageRoots()
{
    QStringList dirs;
    const QString env = qEnvironmentVariable("DDE_SHELL_PACKAGE_PATH");
    for (const QString &dir : env.split(QDir::listSeparator(), Qt::SkipEmptyParts))
        dirs << QDir(dir).absolutePath();
    dirs << QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation))
                .absoluteFilePath(QStringLiteral("dde-shell"))
         << QStringLiteral("/var/lib/linglong/entries/apps/share/dde-shell")
         << QStringLiteral("/usr/local/share/dde-shell")
         << QStringLiteral("/usr/share/dde-shell")
         << QStringLiteral("/var/lib/linglong/entries/share/dde-shell");

    QStringList result;
    QSet<QString> seen;
    for (const QString &dir : std::as_const(dirs)) {
        const QString absolute = QDir(dir).absolutePath();
        if (seen.contains(absolute) || !QDir(absolute).exists())
            continue;
        seen.insert(absolute);
        result << absolute;
    }
    return result;
}

QHash<QString, WidgetPackage> scanWidgetPackages()
{
    QHash<QString, WidgetPackage> result;
    for (const QString &rootPath : packageRoots()) {
        const QDir root(rootPath);
        const QStringList subdirs = root.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
        for (const QString &subdir : subdirs) {
            const QDir packageDir(root.absoluteFilePath(subdir));
            const QString metadataPath = packageDir.absoluteFilePath(QStringLiteral("metadata.json"));
            QFile file(metadataPath);
            if (!file.open(QIODevice::ReadOnly))
                continue;
            QJsonParseError error;
            const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
            if (error.error != QJsonParseError::NoError)
                continue;
            const QJsonObject plugin = document.object().value(QStringLiteral("Plugin")).toObject();
            const QString pluginId = plugin.value(QStringLiteral("Id")).toString();
            const QString category = plugin.value(QStringLiteral("Category")).toString().trimmed();
            const QString url = plugin.value(QStringLiteral("Url")).toString();
            if (pluginId.isEmpty() || url.isEmpty()
                    || category != QLatin1String("DesktopWidget")
                    || result.contains(pluginId)) {
                continue;
            }
            const QString qmlPath = QFileInfo(packageDir.absoluteFilePath(url)).canonicalFilePath();
            const QString canonicalPackageDir = packageDir.canonicalPath();
            if (qmlPath.isEmpty() || canonicalPackageDir.isEmpty()
                    || !qmlPath.startsWith(canonicalPackageDir + QDir::separator())) {
                continue;
            }
            WidgetPackage package;
            package.pluginId = pluginId;
            package.packageDir = canonicalPackageDir;
            package.qmlPath = qmlPath;
            package.qmlModified = QFileInfo(qmlPath).lastModified().toMSecsSinceEpoch();
            result.insert(pluginId, package);
        }
    }
    return result;
}

QVariantMap readInstanceState(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject())
        return {};
    return document.object().toVariantMap();
}

}

WidgetsHost::WidgetsHost(QObject *parent)
    : ds::DApplet(parent)
{
    QString configDir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    if (configDir.isEmpty())
        configDir = QDir::homePath() + QStringLiteral("/.config");
    m_instancesDir = configDir + QStringLiteral("/dde-plugin-manager/instances");
}

WidgetsHost::~WidgetsHost()
{
    for (auto it = m_hosted.begin(); it != m_hosted.end(); ++it) {
        delete it.value();
    }
    m_hosted.clear();
}

bool WidgetsHost::init()
{
    const QString hostServiceName = QStringLiteral("org.deepin.dde.WidgetsHost1");
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.registerService(hostServiceName))
        qWarning().noquote() << "widgetshost: cannot register D-Bus service" << hostServiceName;
    if (!bus.registerObject(QStringLiteral("/org/deepin/dde/WidgetsHost1"),
                            this,
                            QDBusConnection::ExportAllSlots)) {
        qWarning().noquote() << "widgetshost: cannot register D-Bus object";
    }

    refreshPackages();
    qInfo().noquote() << "widgetshost: ready, component packages:" << m_packages.size();

    m_timer = new QTimer(this);
    m_timer->setInterval(100);
    connect(m_timer, &QTimer::timeout, this, [this]() {
        if (++m_ticks % kPackageRefreshTicks == 0) {
            refreshPackages();
        }
        scanInstances();
    });
    m_timer->start();
    scanInstances();
    return true;
}

QStringList WidgetsHost::listHosted() const
{
    QStringList result;
    result.reserve(m_hosted.size());
    for (auto it = m_hosted.cbegin(); it != m_hosted.cend(); ++it) {
        result << QStringLiteral("%1|%2|%3")
                      .arg(it.key(),
                           it.value()->pluginId,
                           it.value()->rootReady ? QStringLiteral("ready")
                                                 : QStringLiteral("loading"));
    }
    result.sort();
    return result;
}

void WidgetsHost::refreshPackages()
{
    m_packages = scanWidgetPackages();
}

void WidgetsHost::scanInstances()
{
    QHash<QString, QVariantMap> current;
    const QDir instancesDir(m_instancesDir);
    const QStringList files = instancesDir.entryList(QStringList{QStringLiteral("*.json")},
                                                     QDir::Files,
                                                     QDir::Name);
    for (const QString &fileName : files) {
        const QString instanceId = QFileInfo(fileName).completeBaseName();
        const QVariantMap state = readInstanceState(instancesDir.absoluteFilePath(fileName));
        if (state.value(QStringLiteral("pluginId")).toString().isEmpty())
            continue;
        current.insert(instanceId, state);
    }

    for (auto it = m_hosted.begin(); it != m_hosted.end();) {
        const QString instanceId = it.key();
        HostedWidget *hosted = it.value();
        const auto stateIt = current.constFind(instanceId);
        const auto packageIt = stateIt == current.constEnd()
                ? m_packages.constEnd()
                : m_packages.constFind(stateIt->value(QStringLiteral("pluginId")).toString());
        const bool valid = stateIt != current.constEnd()
                && packageIt != m_packages.constEnd()
                && packageIt->qmlPath == hosted->qmlPath
                && packageIt->qmlModified == hosted->qmlModified
                && packageIt->pluginId == hosted->pluginId;
        if (!valid) {
            HostedWidget *removed = it.value();
            it = m_hosted.erase(it);
            discardHosted(removed);
        } else {
            ++it;
        }
    }

    for (auto it = current.constBegin(); it != current.constEnd(); ++it) {
        const QString instanceId = it.key();
        const QVariantMap &state = it.value();
        const QString pluginId = state.value(QStringLiteral("pluginId")).toString();
        const auto packageIt = m_packages.constFind(pluginId);
        if (packageIt == m_packages.constEnd())
            continue;

        HostedWidget *hosted = m_hosted.value(instanceId);
        if (!hosted) {
            createHosted(instanceId, state, *packageIt);
            continue;
        }
        if (hosted->state != state)
            applyState(hosted, state);
    }
}

void WidgetsHost::createHosted(const QString &instanceId,
                               const QVariantMap &state,
                               const WidgetPackage &package)
{
    ds::DPluginLoader *loader = ds::DPluginLoader::instance();
    const ds::DPluginMetaData known = loader->plugin(package.pluginId);
    const QString knownUrl = known.isValid()
            ? QFileInfo(known.url()).canonicalFilePath()
            : QString();
    if (!known.isValid() || knownUrl != package.qmlPath) {
        // 新安装或升级的组件包不在 dde-shell 启动时的索引中；让
        // DPluginLoader 重新扫描该包目录，保留完整的 DApplet 生命周期。
        loader->addPackageDir(package.packageDir);
        if (!loader->plugin(package.pluginId).isValid()) {
            qWarning().noquote() << "widgetshost: cannot register component package" << package.pluginId;
            return;
        }
    }

    ds::DAppletData data(package.pluginId);
    data.setId(instanceId);
    ds::DApplet *applet = loader->loadApplet(data);
    if (!applet) {
        qWarning().noquote() << "widgetshost: cannot load component" << package.pluginId;
        return;
    }

    auto *hosted = new HostedWidget;
    hosted->applet = applet;
    hosted->pluginId = package.pluginId;
    hosted->packageDir = package.packageDir;
    hosted->qmlPath = package.qmlPath;
    hosted->qmlModified = package.qmlModified;
    hosted->state = state;
    m_hosted.insert(instanceId, hosted);
    qInfo().noquote() << "widgetshost: loading" << package.pluginId << instanceId;

    if (!applet->load()) {
        qWarning().noquote() << "widgetshost: component load failed" << package.pluginId;
        removeHosted(instanceId);
        return;
    }

    auto *engine = new ds::DQmlEngine(applet, applet);
    connect(engine, &ds::DQmlEngine::createFinished, this, [this, instanceId, engine, applet]() {
        HostedWidget *hosted = m_hosted.value(instanceId);
        if (!hosted || hosted->applet != applet)
            return;
        QObject *root = engine->rootObject();
        if (!root) {
            qWarning().noquote() << "widgetshost: component QML create failed" << hosted->pluginId;
            removeHosted(instanceId);
            return;
        }
        applet->setRootObject(root);
        engine->completeCreate();
        hosted->root = root;
        hosted->rootReady = true;
        root->setProperty("hostManaged", true);
        root->setProperty("hostState", hosted->state);
        qInfo().noquote() << "widgetshost: showing" << hosted->pluginId << instanceId;
    });

    engine->create();
    if (!applet->init()) {
        qWarning().noquote() << "widgetshost: component init failed" << package.pluginId;
        removeHosted(instanceId);
    }
}

void WidgetsHost::applyState(HostedWidget *hosted, const QVariantMap &state)
{
    hosted->state = state;
    if (hosted->rootReady && hosted->root)
        hosted->root->setProperty("hostState", state);
}

void WidgetsHost::removeHosted(const QString &instanceId)
{
    HostedWidget *hosted = m_hosted.take(instanceId);
    if (!hosted)
        return;
    discardHosted(hosted);
}

void WidgetsHost::discardHosted(HostedWidget *hosted)
{
    if (hosted->root)
        hosted->root->setProperty("visible", false);
    if (hosted->applet)
        hosted->applet->deleteLater();
    qInfo().noquote() << "widgetshost: stopping" << hosted->pluginId;
    delete hosted;
}

D_APPLET_CLASS(WidgetsHost)

#include "widgetshost.moc"
