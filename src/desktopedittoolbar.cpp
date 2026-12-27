// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "desktopedittoolbar.h"

#include <QAbstractButton>
#include <QFont>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QScreen>
#include <QShowEvent>
#include <QWindow>

#include <DFontSizeManager>

#include <dde-shell/dlayershellwindow.h>

DWIDGET_USE_NAMESPACE

namespace {
constexpr int ToolbarTopMargin = 16;
constexpr int ToolbarHeight = 56;
constexpr int ToolbarMinWidth = 360;
}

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
    layout->setContentsMargins(20, 10, 12, 10);
    layout->setSpacing(16);

    m_label = new DLabel(tr("拖动桌面小组件调整位置"), this);
    m_label->setFocusPolicy(Qt::NoFocus);
    DFontSizeManager::instance()->bind(m_label, DFontSizeManager::T7, QFont::Medium);
    layout->addWidget(m_label, 0, Qt::AlignVCenter);

    m_doneButton = new DSuggestButton(tr("完成"), this);
    m_doneButton->setFocusPolicy(Qt::NoFocus);
    m_doneButton->setFixedHeight(36);
    m_doneButton->setMinimumWidth(84);
    layout->addWidget(m_doneButton, 0, Qt::AlignVCenter);
    connect(m_doneButton, &QAbstractButton::clicked, this, [this](bool) {
        Q_EMIT exitRequested();
    });

    const int width = qMax(ToolbarMinWidth, sizeHint().width());
    setFixedSize(width, ToolbarHeight);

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
    layerShell->setTopMargin(ToolbarTopMargin);
    // layer-shell 没有“水平居中”锚点，用左边距把固定宽度的工具条摆到屏幕顶部中间
    const int leftMargin = qMax(0, (m_screen->geometry().width() - width()) / 2);
    layerShell->setLeftMargin(leftMargin);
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
