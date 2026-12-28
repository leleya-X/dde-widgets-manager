// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef WIDGETINSTANCE_H
#define WIDGETINSTANCE_H

#include <QList>
#include <QJsonObject>
#include <QPoint>
#include <QPointF>
#include <QRect>
#include <QSize>
#include <QString>

/*!
 * 一个桌面小组件实例（对应 KDE Plasma 的 applet 实例）。
 *
 * 插件包只声明插件类型；同一插件类型可以有多个实例，每个实例有自己的
 * 状态文件（位置、尺寸，以及后续的按实例配置），类似 plasma 的 appletsrc
 * 为每个 applet 保存一份配置。位置文件由管理器写、插件 QML 读。
 */
struct WidgetInstance
{
    QString id;
    QString pluginId;
    QString stateFile; // 绝对路径
    QRect rect;        // 全局逻辑坐标下的外框
};

namespace WidgetInstances {

// 旧版 `dde-shell -p <pluginId>` 启动方式使用的附加位置参数前缀：
//   dde-plugin-manager-instance=file:///path/to/<instance>.json
// 新宿主模式改用 QML 根对象上的 hostManaged/hostState 注入；该参数保留给
// 兼容旧组件和手工调试，dde-shell 会忽略，QML 可从 Qt.application.arguments 取用。
inline QString argumentPrefix() { return QStringLiteral("dde-plugin-manager-instance="); }

// 用户实例目录：~/.config/dde-plugin-manager/instances
QString directory();

// 读取所有合法实例（跳过无法解析的文件）
QList<WidgetInstance> loadAll();

// 创建新实例并写入状态文件；失败返回 id 为空的实例
WidgetInstance create(const QString &pluginId, const QPoint &center, const QSize &size);

// 删除实例状态文件
bool remove(const WidgetInstance &instance);

// 生成传给 dde-shell 的位置参数
QString processArgument(const WidgetInstance &instance);

// 原子地更新实例的 x/y（中心，逻辑像素），保留文件里其他字段
bool writeCenter(const QString &stateFile, const QPointF &center);

// 原子地更新实例的 x/y（中心）+ width/height，保留文件里其他字段
bool writeGeometry(const QString &stateFile, const QRect &rect);

// 读取/原子更新某个实例的 config 对象，保留位置等其他字段
QJsonObject config(const QString &stateFile);
bool writeConfig(const QString &stateFile, const QJsonObject &config);

} // namespace WidgetInstances

#endif // WIDGETINSTANCE_H
