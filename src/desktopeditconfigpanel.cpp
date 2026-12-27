// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "desktopeditconfigpanel.h"

#include <QAbstractButton>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLayout>
#include <QScreen>
#include <QWindow>

#include <DCommandLinkButton>

#include <dde-shell/dlayershellwindow.h>

DWIDGET_USE_NAMESPACE

DesktopEditConfigPanel::DesktopEditConfigPanel(QScreen *screen,
                                               const QString &text,
                                               const QString &scopeId,
                                               QWidget *parent)
    : DBlurEffectWidget(parent)
    , m_screen(screen)
    , m_scopeId(scopeId)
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
    layout->setSizeConstraint(QLayout::SetFixedSize);

    // 按钮本身保持原来的“配置<组件名>”DTK DCommandLinkButton，不跟随框架改写
    auto *button = new DCommandLinkButton(text, this);
    button->setFocusPolicy(Qt::NoFocus);
    button->setCursor(Qt::PointingHandCursor);
    button->setAttribute(Qt::WA_NoMousePropagation, true);
    button->setToolTip(text);
    connect(button, &QAbstractButton::clicked, this, [this](bool) {
        Q_EMIT configureRequested();
    });
    layout->addWidget(button, 0, Qt::AlignVCenter);

    adjustSize();

    m_windowHandle = new DPlatformWindowHandle(this, this);
    applyStyle();
    setupLayerShell();
}

void DesktopEditConfigPanel::setPanelStyle(quint8 maskAlpha, int radius)
{
    m_maskAlpha = maskAlpha;
    m_radius = qMax(0, radius);
    applyStyle();
}

void DesktopEditConfigPanel::applyStyle()
{
    setMaskAlpha(m_maskAlpha);
    if (m_windowHandle)
        m_windowHandle->setWindowRadius(m_radius);
}

void DesktopEditConfigPanel::setTargetPosition(const QPoint &position)
{
    if (m_targetPosition == position)
        return;
    m_targetPosition = position;
    updateLayerShellMargins();
}

void DesktopEditConfigPanel::setupLayerShell()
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
    layerShell->setScope(QStringLiteral("dde-plugin-manager/widget-config/") + m_scopeId);
    m_layerShellReady = true;
    updateLayerShellMargins();
}

void DesktopEditConfigPanel::updateLayerShellMargins()
{
    if (!m_layerShellReady || !m_screen)
        return;
    QWindow *handle = windowHandle();
    if (!handle)
        return;
    auto *layerShell = ds::DLayerShellWindow::get(handle);
    if (!layerShell)
        return;

    // target position is already local to this panel's screen
    layerShell->setTopMargin(qMax(0, m_targetPosition.y()));
    layerShell->setLeftMargin(qMax(0, m_targetPosition.x()));
}
