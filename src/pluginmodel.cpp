// SPDX-FileCopyrightText: 2018 - 2026 UnionTech Software Technology Co., Ltd.
// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "pluginmodel.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QStandardPaths>
#include <QDebug>
#include <algorithm>

#include <DConfig>

DCORE_USE_NAMESPACE

static constexpr auto AppId = "org.deepin.dde.shell";
static constexpr auto ConfigName = "org.deepin.dde.shell";
static constexpr auto EnableKey = "enable";

PluginModel::PluginModel(ListView *list, QObject *parent)
    : QAbstractListModel(parent)
    , m_list(list)
{
    reload();
}

const QList<ItemData *> PluginModel::data()
{
    return m_data;
}

int PluginModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_data.size();
}

QVariant PluginModel::data(const QModelIndex &index, int role) const
{
    Q_UNUSED(role)
    if (index.isValid() && index.row() < m_data.size()) {
        QPointer<ItemData> dt = m_data.at(index.row());
        return QVariant::fromValue(dt);
    }
    return QVariant();
}

Qt::ItemFlags PluginModel::flags(const QModelIndex &index) const
{
    if (index.isValid()) {
        if (m_list != nullptr)
            m_list->openPersistentEditor(index);
        return QAbstractListModel::flags(index) | Qt::ItemIsEditable;
    }
    return QAbstractListModel::flags(index);
}

void PluginModel::reload()
{
    beginResetModel();
    qDeleteAll(m_data);
    m_data.clear();

    // 包搜索路径与 dde-shell DPluginLoaderPrivate::builtinPackagePaths 保持一致
    const QString userRoot = QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)).absoluteFilePath(QStringLiteral("dde-shell"));

    QStringList dirs;
    const QString env = qEnvironmentVariable("DDE_SHELL_PACKAGE_PATH");
    for (const QString &d : env.split(QLatin1Char(':'), Qt::SkipEmptyParts))
        dirs << QDir(d).absolutePath();
    dirs << userRoot
         << QStringLiteral("/var/lib/linglong/entries/apps/share/dde-shell")
         << QStringLiteral("/usr/local/share/dde-shell")
         << QStringLiteral("/usr/share/dde-shell")
         << QStringLiteral("/var/lib/linglong/entries/share/dde-shell");

    QStringList ordered;
    QSet<QString> seenDir;
    for (const QString &d : std::as_const(dirs)) {
        const QString abs = QDir(d).absolutePath();
        if (seenDir.contains(abs) || !QDir(abs).exists())
            continue;
        seenDir.insert(abs);
        ordered << abs;
    }

    QSet<QString> seenId;
    QList<ItemData *> items;
    for (const QString &dir : std::as_const(ordered)) {
        QDir root(dir);
        const QStringList subs = root.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
        for (const QString &sub : subs) {
            const QString metaPath = root.absoluteFilePath(sub + QStringLiteral("/metadata.json"));
            QFile file(metaPath);
            if (!file.open(QIODevice::ReadOnly))
                continue;
            QJsonParseError err;
            const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
            if (err.error != QJsonParseError::NoError)
                continue;
            const QJsonObject plugin = doc.object().value(QStringLiteral("Plugin")).toObject();
            const QString id = plugin.value(QStringLiteral("Id")).toString();
            if (id.isEmpty() || seenId.contains(id))
                continue;
            // 只管理桌面插件（第三方插件），不触碰 dde-shell 系统功能 applet
            if (id.startsWith(QLatin1String("org.deepin.ds.")) || id.startsWith(QLatin1String("org.deepin.dde.")))
                continue;
            seenId.insert(id);

            auto *item = new ItemData(this);
            item->id = id;
            item->version = plugin.value(QStringLiteral("Version")).toString();
            item->url = plugin.value(QStringLiteral("Url")).toString();
            item->parentId = plugin.value(QStringLiteral("Parent")).toString();
            item->containmentType = plugin.value(QStringLiteral("ContainmentType")).toString();
            item->category = plugin.value(QStringLiteral("Category")).toString();
            item->displayName = plugin.value(QStringLiteral("Name")).toString();
            item->widgetDescription = plugin.value(QStringLiteral("Description")).toString();
            item->widgetWidth = qMax(1, plugin.value(QStringLiteral("Width")).toInt(300));
            item->widgetHeight = qMax(1, plugin.value(QStringLiteral("Height")).toInt(128));
            item->widgetMinWidth = qMax(0, plugin.value(QStringLiteral("MinWidth")).toInt(0));
            item->widgetMinHeight = qMax(0, plugin.value(QStringLiteral("MinHeight")).toInt(0));
            item->path = root.absoluteFilePath(sub);
            const QDir pluginDir(item->path);
            const QString pluginRoot = pluginDir.canonicalPath();
            QStringList previewNames;
            const QString declaredPreview = plugin.value(QStringLiteral("Preview")).toString();
            if (!declaredPreview.isEmpty())
                previewNames << declaredPreview;
            previewNames << QStringLiteral("preview.png")
                         << QStringLiteral("preview.jpg")
                         << QStringLiteral("preview.jpeg")
                         << QStringLiteral("preview.webp")
                         << QStringLiteral("preview.svg");
            for (const QString &previewName : previewNames) {
                const QFileInfo previewInfo(pluginDir.absoluteFilePath(previewName));
                if (!previewInfo.isFile())
                    continue;
                const QString canonicalPreview = previewInfo.canonicalFilePath();
                if (pluginRoot.isEmpty() || canonicalPreview.isEmpty()
                        || !canonicalPreview.startsWith(pluginRoot + QDir::separator()))
                    continue;
                item->previewPath = canonicalPreview;
                break;
            }
            item->source = (dir == userRoot) ? QStringLiteral("user") : QStringLiteral("system");
            item->isRoot = (item->containmentType == QLatin1String("Panel") && item->parentId.isEmpty());

            auto *config = DConfig::create(QString::fromLatin1(AppId),
                                           QString::fromLatin1(ConfigName),
                                           QLatin1Char('/') + id, item);
            if (config && config->isValid()) {
                item->setConfig(config);
                connect(config, &DConfig::valueChanged, this, [this, item](const QString &key) {
                    qInfo() << "DConfig valueChanged" << item->id << key;
                    if (key != QLatin1String(EnableKey))
                        return;
                    item->syncFromConfig();
                    const int row = m_data.indexOf(item);
                    if (row >= 0)
                        Q_EMIT QAbstractItemModel::dataChanged(index(row, 0), index(row, 0), {});
                });
            }
            if (!config || !config->isValid()) qWarning() << "invalid DConfig for" << id;
            items << item;
        }
    }

    std::sort(items.begin(), items.end(), [](ItemData *a, ItemData *b) {
        if (a->isRoot != b->isRoot)
            return a->isRoot;
        return a->id < b->id;
    });

    m_data = items;
    int validCount = 0;
    for (auto *it : std::as_const(m_data)) if (it->config() && it->config()->isValid()) ++validCount;
    qInfo() << "PluginModel loaded" << m_data.size() << "plugins, valid configs" << validCount;
    endResetModel();
    Q_EMIT dataChanged();
}
