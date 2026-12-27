// SPDX-FileCopyrightText: 2018 - 2026 UnionTech Software Technology Co., Ltd.
// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef ITEMDATA_H
#define ITEMDATA_H

#include <QDateTime>
#include <QFontMetrics>
#include <QObject>
#include <QString>

namespace Dtk {
namespace Core {
class DConfig;
}
}

/*!
 * \~chinese \class ItemData
 * \~chinese \brief 基于 dde-clipboard 的 ItemData 改造：每个条目对应一个 dde-shell 插件。
 */
class ItemData : public QObject
{
    Q_OBJECT
public:
    explicit ItemData(QObject *parent = nullptr);

    // 插件元数据（替代剪切板的剪贴数据）
    QString id;
    QString displayName;
    QString widgetDescription;
    QString version;
    QString url;
    QString parentId;
    QString containmentType;
    QString category;
    QString source;      // user / system
    QString path;
    QString previewPath; // 插件预览图（可选，来自 metadata.Preview 或 preview.*）
    bool isRoot = false;
    bool enabled = true;
    // 桌面上的默认尺寸（宿主编辑模式需要知道组件外框大小来做命中检测）；
    // 来自 metadata.json 的 Plugin.Width / Plugin.Height
    int widgetWidth = 300;
    int widgetHeight = 128;
    // 可选：插件声明的最小编辑尺寸；0 表示由管理器按默认尺寸取一个下限
    int widgetMinWidth = 0;
    int widgetMinHeight = 0;

    // 兼容剪切板 ItemWidget / ItemDelegate / ListView 使用的接口
    QString title() { return displayName.isEmpty() ? id : displayName; }
    QString subTitle();
    const QDateTime &time() { return m_createTime; }
    QString text() const { return description(); }
    int textSize() const { return 0; }
    QString description() const;
    QString statusText() const;
    int itemHeightWithFontMetrics(const QFontMetrics &) const { return 200; }
    bool dataEnabled() { return enabled; }

    Dtk::Core::DConfig *config() const { return m_config; }
    void setConfig(Dtk::Core::DConfig *config);
    void syncFromConfig();
    void setEnabled(bool value);

Q_SIGNALS:
    void enabledChanged(bool enabled);

private:
    Dtk::Core::DConfig *m_config = nullptr;
    QDateTime m_createTime;
};

#endif // ITEMDATA_H
