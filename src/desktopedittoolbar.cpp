// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "desktopedittoolbar.h"

#include <QFont>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLayout>
#include <QResizeEvent>
#include <QScreen>
#include <QShowEvent>
#include <QWindow>

#include <DFontSizeManager>

#include <dde-shell/dlayershellwindow.h>

DWIDGET_USE_NAMESPACE

DesktopEditToolbar::DesktopEditToolbar(QScreen *screen, QWidget *parent)
    : DBlurEffectWidget(parent)
    , m_screen(screen)
{
    if (!m_screen)
        m_screen = QGuiApplication::primaryScreen();

    setWindowFlags(Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    setFocusPolicy(Qt::NoFocus);

    setBlendMode(DBlurEffectWidget::BehindWindowBlend);
    setMaskColor(DBlurEffectWidget::AutoColor);

    auto *layout = new QHBoxLayout(this);
    // 工具条完全由内容决定大小：不写死宽高/最小宽度，也不再额外撑出空白
    layout->setSizeConstraint(QLayout::SetFixedSize);

    m_label = new DLabel(tr("拖动桌面小组件调整位置"), this);
    m_label->setFocusPolicy(Qt::NoFocus);
    DFontSizeManager::instance()->bind(m_label, DFontSizeManager::T7, QFont::Medium);
    layout->addWidget(m_label, 0, Qt::AlignVCenter);

    m_doneButton = new IconButton(tr("完成"), this);
    m_doneButton->setFocusPolicy(Qt::StrongFocus);
    m_doneButton->setBackOpacity(200);
    layout->addWidget(m_doneButton, 0, Qt::AlignVCenter);
    connect(m_doneButton, &IconButton::clicked, this, [this]() {
        Q_EMIT exitRequested();
    });

    adjustSize();

    m_windowHandle = new DPlatformWindowHandle(this, this);
    applyStyle();
    setupLayerShell();
}

void DesktopEditToolbar::setupLayerShell()
{
    QWindow *handle = windowHandle();
    if (!handle) {
        createWinId();
        handle = windowHandle();
    }
    if (!handle || !m_screen)
        return;

    handle->setScreen(m_screen);
    auto *layerShell = ds::DLayerShellWindow::get(handle);
    if (!layerShell)
        return;

    using Anchors = ds::DLayerShellWindow::Anchors;
    layerShell->setScreenConfiguration(ds::DLayerShellWindow::ScreenFromQWindow);
    layerShell->setAnchors(Anchors(ds::DLayerShellWindow::AnchorTop)
                           | ds::DLayerShellWindow::AnchorLeft);
    layerShell->setLayer(ds::DLayerShellWindow::LayerOverlay);
    layerShell->setExclusiveZone(0);
    layerShell->setKeyboardInteractivity(ds::DLayerShellWindow::KeyboardInteractivityNone);
    layerShell->setScope(QStringLiteral("dde-plugin-manager/desktop-edit-toolbar"));
    m_layerShellReady = true;
    updateLayerShellMargins();
}

void DesktopEditToolbar::updateLayerShellMargins()
{
    if (!m_layerShellReady || !m_screen)
        return;
    QWindow *handle = windowHandle();
    if (!handle)
        return;
    auto *layerShell = ds::DLayerShellWindow::get(handle);
    if (!layerShell)
        return;

    // 位置/间距都按工具条自身尺寸推算，不写死像素值；宽度变化（字体/语言）时会重新居中
    layerShell->setTopMargin(height() / 4);
    layerShell->setLeftMargin(qMax(0, (m_screen->geometry().width() - width()) / 2));
}

void DesktopEditToolbar::applyStyle()
{
    setMaskAlpha(m_maskAlpha);
    if (m_windowHandle)
        m_windowHandle->setWindowRadius(m_radius);
}

void DesktopEditToolbar::setPanelStyle(quint8 maskAlpha, int radius)
{
    m_maskAlpha = maskAlpha;
    m_radius = qMax(0, radius);
    applyStyle();
}

void DesktopEditToolbar::showEvent(QShowEvent *event)
{
    DBlurEffectWidget::showEvent(event);
}

void DesktopEditToolbar::resizeEvent(QResizeEvent *event)
{
    DBlurEffectWidget::resizeEvent(event);
    updateLayerShellMargins();
}
