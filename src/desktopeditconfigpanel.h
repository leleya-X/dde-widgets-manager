// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef DESKTOPEDITCONFIGPANEL_H
#define DESKTOPEDITCONFIGPANEL_H

#include <QWidget>

/*!
 * 编辑模式里“配置<组件名>”入口的外框。
 *
 * 它只是 DesktopEditOverlay 的一个普通子控件，和右上角 X 按钮处于同一层级，
 * 不创建悬浮顶层窗口，不启用窗口级模糊。内部仍然是原来的 DTK
 * DCommandLinkButton；外框仅按顶部“完成”工具条的 DBlurEffectWidget 面板
 * 配色/透明度/圆角绘制，视觉上看起来一致。
 */
class DesktopEditConfigPanel : public QWidget
{
    Q_OBJECT
public:
    explicit DesktopEditConfigPanel(const QString &text, QWidget *parent = nullptr);

    void setPanelStyle(quint8 maskAlpha, int radius);

Q_SIGNALS:
    void configureRequested();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    quint8 m_maskAlpha = 204;
    int m_radius = 0;
};

#endif // DESKTOPEDITCONFIGPANEL_H
