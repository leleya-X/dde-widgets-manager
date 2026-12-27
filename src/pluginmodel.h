// SPDX-FileCopyrightText: 2018 - 2026 UnionTech Software Technology Co., Ltd.
// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef PLUGINMODEL_H
#define PLUGINMODEL_H

#include <QAbstractListModel>
#include <QList>

#include "listview.h"
#include "itemdata.h"

/*!
 * \~chinese \class PluginModel
 * \~chinese \brief 基于 dde-clipboard 的 ClipboardModel 改造：数据源从剪贴板历史
 * 替换为 dde-shell 插件包（扫描包目录 + 读写 DConfig enable）。
 */
class PluginModel : public QAbstractListModel
{
    Q_OBJECT
public:
    explicit PluginModel(ListView *list, QObject *parent = nullptr);

    const QList<ItemData *> data();

public Q_SLOTS:
    // 对应剪切板 clear()：小组件管理器里为重新扫描插件并刷新列表
    void reload();

Q_SIGNALS:
    void dataChanged();

protected:
    int rowCount(const QModelIndex &parent) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

private:
    QList<ItemData *> m_data;
    ListView *m_list;
};

#endif // PLUGINMODEL_H
