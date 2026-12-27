// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef WIDGETCONFIGDIALOG_H
#define WIDGETCONFIGDIALOG_H

#include <QString>

class QWidget;

namespace WidgetConfigDialog {

// 使用插件包内的 DTK DSettings 描述文件（settings.json）生成标准设置界面，
// 配置值写入实例状态文件的 config 对象。
bool open(QWidget *parent,
          const QString &title,
          const QString &settingsFile,
          const QString &stateFile,
          QString *error);

} // namespace WidgetConfigDialog

#endif // WIDGETCONFIGDIALOG_H
