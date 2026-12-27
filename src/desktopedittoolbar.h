// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef DESKTOPEDITTOOLBAR_H
#define DESKTOPEDITTOOLBAR_H

#include <DBlurEffectWidget>
#include <DLabel>
#include <DPlatformWindowHandle>

#include "iconbutton.h"

class QScreen;

/*!
 * 桌面编辑模式顶部的“完成”工具条。
 *
 * 这里是独立的顶层 DBlurEffectWidget 窗口（和右侧管理器面板完全相同的材质机制），
 * 窗口尺寸只有工具条本身，所以不会把整个编辑层/桌面都模糊掉。内部的提示文字、
 * “完成”按钮分别使用 DTK 原生 DLabel / 管理器同款 IconButton；工具条不写死宽高，
 * 完全由布局和控件 sizeHint 决定。
 */
class DesktopEditToolbar : public Dtk::Widget::DBlurEffectWidget
{
    Q_OBJECT
public:
    explicit DesktopEditToolbar(QScreen *screen, QWidget *parent = nullptr);

    QScreen *targetScreen() const { return m_screen; }
    void setPanelStyle(quint8 maskAlpha, int radius);

Q_SIGNALS:
    void exitRequested();

protected:
    void showEvent(QShowEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void setupLayerShell();
    void updateLayerShellMargins();
    void applyStyle();

    QScreen *m_screen = nullptr;
    Dtk::Widget::DLabel *m_label = nullptr;
    IconButton *m_doneButton = nullptr;
    Dtk::Widget::DPlatformWindowHandle *m_windowHandle = nullptr;
    quint8 m_maskAlpha = 204;
    int m_radius = 0;
    bool m_layerShellReady = false;
};

#endif // DESKTOPEDITTOOLBAR_H
