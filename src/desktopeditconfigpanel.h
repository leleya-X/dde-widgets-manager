// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef DESKTOPEDITCONFIGPANEL_H
#define DESKTOPEDITCONFIGPANEL_H

#include <DBlurEffectWidget>
#include <DPlatformWindowHandle>

#include <QPoint>
#include <QString>

class QScreen;

/*!
 * 编辑模式里每个“配置<组件名>”入口的独立小窗口。
 *
 * 这里复刻顶部“完成”工具条的框体：同样是单独的顶层 DBlurEffectWidget 小窗口，
 * 只模糊自身范围，不把全屏编辑层打开模糊。窗口内部仍然是原来的 DTK
 * DCommandLinkButton，不更换按钮类型/文字样式。每个面板使用自己的 layer-shell
 * scope，并通过 Top/Left margin 跟随对应小组件的位置。
 */
class DesktopEditConfigPanel : public Dtk::Widget::DBlurEffectWidget
{
    Q_OBJECT
public:
    explicit DesktopEditConfigPanel(QScreen *screen,
                                    const QString &text,
                                    const QString &scopeId,
                                    QWidget *parent = nullptr);

    void setPanelStyle(quint8 maskAlpha, int radius);
    void setTargetPosition(const QPoint &position);

Q_SIGNALS:
    void configureRequested();

private:
    void setupLayerShell();
    void updateLayerShellMargins();
    void applyStyle();

    QScreen *m_screen = nullptr;
    QString m_scopeId;
    QPoint m_targetPosition;
    Dtk::Widget::DPlatformWindowHandle *m_windowHandle = nullptr;
    quint8 m_maskAlpha = 204;
    int m_radius = 0;
    bool m_layerShellReady = false;
};

#endif // DESKTOPEDITCONFIGPANEL_H
