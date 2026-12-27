// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "widgetconfigdialog.h"
#include "widgetinstance.h"

#include <DSettings>
#include <DSettingsDialog>
#include <DTitlebar>
#include <dsettingsbackend.h>

#include <QAbstractButton>
#include <QDebug>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QMetaObject>
#include <QPointer>
#include <QThread>
#include <QVariant>

DCORE_USE_NAMESPACE
DWIDGET_USE_NAMESPACE

namespace {

class InstanceConfigBackend : public DSettingsBackend
{
public:
    explicit InstanceConfigBackend(const QString &stateFile)
        : m_stateFile(stateFile)
        , m_config(WidgetInstances::config(stateFile))
    {
    }

    QStringList keys() const override
    {
        QStringList result;
        flatten(m_config, QString(), &result);
        return result;
    }

    QVariant getOption(const QString &key) const override
    {
        return valueAtPath(m_config, key.split(QLatin1Char('.'))).toVariant();
    }

    void doSync() override
    {
        // 每次修改都立即原子写回实例状态文件
    }

protected:
    void doSetOption(const QString &key, const QVariant &value) override
    {
        const QStringList path = key.split(QLatin1Char('.'), Qt::SkipEmptyParts);
        if (path.isEmpty())
            return;
        setAtPath(m_config, path, QJsonValue::fromVariant(value));
        if (!WidgetInstances::writeConfig(m_stateFile, m_config))
            qWarning() << "cannot write widget config:" << m_stateFile;
    }

private:
    static void flatten(const QJsonObject &object, const QString &prefix, QStringList *result)
    {
        for (auto it = object.begin(); it != object.end(); ++it) {
            const QString key = prefix.isEmpty() ? it.key() : prefix + QLatin1Char('.') + it.key();
            if (it.value().isObject())
                flatten(it.value().toObject(), key, result);
            else
                result->append(key);
        }
    }

    static QJsonValue valueAtPath(const QJsonObject &object, const QStringList &path)
    {
        QJsonValue value(object);
        for (const QString &part : path) {
            if (!value.isObject())
                return {};
            value = value.toObject().value(part);
        }
        return value;
    }

    static void setAtPath(QJsonObject &object, const QStringList &path, const QJsonValue &value)
    {
        if (path.size() == 1) {
            object.insert(path.first(), value);
            return;
        }
        QJsonObject child = object.value(path.first()).toObject();
        setAtPath(child, path.mid(1), value);
        object.insert(path.first(), child);
    }

    QString m_stateFile;
    QJsonObject m_config;
};

} // namespace

bool WidgetConfigDialog::open(QWidget *parent,
                              const QString &title,
                              const QString &settingsFile,
                              const QString &stateFile,
                              QString *error)
{
    if (!QFileInfo::exists(settingsFile)) {
        if (error)
            *error = QStringLiteral("插件没有提供 settings.json");
        return false;
    }

    QPointer<DSettings> settings = DSettings::fromJsonFile(settingsFile);
    if (!settings || settings->groupKeys().isEmpty()) {
        if (error)
            *error = QStringLiteral("settings.json 不是合法的 DTK 设置描述");
        return false;
    }

    auto *backend = new InstanceConfigBackend(stateFile);
    settings->setBackend(backend);

    DSettingsDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.updateSettings(settings);
    dialog.setResetVisible(true);
    if (DTitlebar *titleBar = dialog.findChild<DTitlebar *>())
        titleBar->setTitle(title);
    if (QAbstractButton *reset = dialog.findChild<QAbstractButton *>(QStringLiteral("SettingsContentReset")))
        reset->setText(QObject::tr("恢复默认"));
    dialog.exec();

    // 让已排队的 setOption 事件在后台线程中全部落盘，再停止该线程
    QThread *thread = backend->thread();
    if (thread && thread != QThread::currentThread()) {
        QMetaObject::invokeMethod(backend, []() {}, Qt::BlockingQueuedConnection);
        thread->quit();
        thread->wait();
    }
    delete backend;
    delete settings.data();
    return true;
}
