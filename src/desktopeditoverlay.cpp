// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "desktopeditoverlay.h"
#include "widgetinstance.h"

#include <QAbstractButton>
#include <QDebug>
#include <QFont>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <QScreen>
#include <QShowEvent>
#include <QWindow>

#include <DFontSizeManager>

#include <dde-shell/dlayershellwindow.h>

DWIDGET_USE_NAMESPACE

namespace {
// 编辑层放在 LayerButtom：高于桌面图标画布/壁纸/小组件（LayerBackground），
// 低于普通应用窗口（layer-shell 语义：background < buttom < normal < top < overlay），
// 因此编辑桌面时不会挡住正在使用的应用窗口。
constexpr int ToolbarTopMargin = 16;
constexpr int ToolbarHeight = 56;
constexpr int ToolbarMinWidth = 360;
constexpr int NameGap = 6;
constexpr int WidgetRadius = 18;
constexpr int ChromeMargin = 8;
constexpr int CloseButtonSize = 24;
}

DesktopEditOverlay::DesktopEditOverlay(QScreen *screen, QWidget *parent)
    : QWidget(parent)
    , m_screen(screen)
{
    if (!m_screen)
        m_screen = QGuiApplication::primaryScreen();

    setWindowFlags(Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setCursor(Qt::ArrowCursor);
    setGeometry(m_screen->geometry());

    setupLayerShell();
    setupChrome();
}

void DesktopEditOverlay::setupLayerShell()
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
                           | ds::DLayerShellWindow::AnchorBottom
                           | ds::DLayerShellWindow::AnchorLeft
                           | ds::DLayerShellWindow::AnchorRight);
    layerShell->setLayer(ds::DLayerShellWindow::LayerButtom);
    layerShell->setExclusiveZone(0);
    layerShell->setKeyboardInteractivity(ds::DLayerShellWindow::KeyboardInteractivityOnDemand);
    layerShell->setScope(QStringLiteral("dde-plugin-manager/desktop-edit"));
}

void DesktopEditOverlay::setupChrome()
{
    // ---- 顶部“完成”工具条：与右侧管理器面板相同的 DBlurEffectWidget 材质 ----
    m_toolbar = new DBlurEffectWidget(this);
    m_toolbar->setObjectName(QStringLiteral("DesktopEditToolbar"));
    m_toolbar->setAttribute(Qt::WA_NoMousePropagation, true);
    m_toolbar->setFocusPolicy(Qt::NoFocus);
    m_toolbar->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    auto *barLayout = new QHBoxLayout(m_toolbar);
    barLayout->setContentsMargins(20, 10, 12, 10);
    barLayout->setSpacing(16);

    m_toolbarLabel = new DLabel(tr("拖动桌面小组件调整位置"), m_toolbar);
    m_toolbarLabel->setFocusPolicy(Qt::NoFocus);
    DFontSizeManager::instance()->bind(m_toolbarLabel, DFontSizeManager::T7, QFont::Medium);
    barLayout->addWidget(m_toolbarLabel, 0, Qt::AlignVCenter);

    m_doneButton = new DSuggestButton(tr("完成"), m_toolbar);
    m_doneButton->setFocusPolicy(Qt::NoFocus);
    m_doneButton->setFixedHeight(36);
    m_doneButton->setMinimumWidth(84);
    barLayout->addWidget(m_doneButton, 0, Qt::AlignVCenter);

    m_toolbar->setFixedHeight(ToolbarHeight);
    m_toolbar->setMinimumWidth(ToolbarMinWidth);
    connect(m_doneButton, &QAbstractButton::clicked, this, [this](bool) {
        Q_EMIT exitRequested();
    });

    // ---- 悬停/拖动时的实例名标签：同为毛玻璃材质，不拦截鼠标 ----
    m_namePanel = new DBlurEffectWidget(this);
    m_namePanel->setObjectName(QStringLiteral("DesktopEditNamePanel"));
    m_namePanel->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    m_namePanel->setFocusPolicy(Qt::NoFocus);
    m_namePanel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    auto *nameLayout = new QHBoxLayout(m_namePanel);
    nameLayout->setContentsMargins(12, 4, 12, 4);
    nameLayout->setSpacing(0);

    m_nameLabel = new DLabel(m_namePanel);
    m_nameLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    m_nameLabel->setFocusPolicy(Qt::NoFocus);
    DFontSizeManager::instance()->bind(m_nameLabel, DFontSizeManager::T8, QFont::Medium);
    nameLayout->addWidget(m_nameLabel, 0, Qt::AlignCenter);
    m_namePanel->hide();

    // ---- 实例移除按钮：DTK 原生标题栏关闭按钮 ----
    m_closeButton = new DWindowCloseButton(this);
    m_closeButton->setFixedSize(CloseButtonSize, CloseButtonSize);
    m_closeButton->setFocusPolicy(Qt::NoFocus);
    m_closeButton->setCursor(Qt::PointingHandCursor);
    m_closeButton->setToolTip(tr("移除小组件"));
    m_closeButton->hide();
    connect(m_closeButton, &QAbstractButton::clicked, this, [this](bool) {
        const int index = activeWidgetIndex();
        if (index >= 0 && index < m_widgets.size())
            Q_EMIT removeRequested(m_widgets.at(index).id);
    });

    applyPanelStyle();
}

void DesktopEditOverlay::applyPanelStyle()
{
    const auto stylePanel = [this](DBlurEffectWidget *panel, int radius) {
        if (!panel)
            return;
        // 与右侧管理器面板一样走 compositor 窗口模糊 + AutoColor 蒙层
        panel->setBlendMode(DBlurEffectWidget::BehindWindowBlend);
        panel->setMaskColor(DBlurEffectWidget::AutoColor);
        panel->setMaskAlpha(m_maskAlpha);
        panel->setBlurRectXRadius(radius);
        panel->setBlurRectYRadius(radius);
    };
    stylePanel(m_toolbar, m_panelRadius);
    stylePanel(m_namePanel, qMin(m_panelRadius, 12));
}

void DesktopEditOverlay::setPanelStyle(quint8 maskAlpha, int radius)
{
    m_maskAlpha = maskAlpha;
    m_panelRadius = qMax(0, radius);
    applyPanelStyle();
}

void DesktopEditOverlay::setWidgets(const QList<WidgetInfo> &widgets)
{
    m_widgets = widgets;
    m_dragIndex = -1;
    m_hoverIndex = -1;
    m_writeWarned = false;
    if (m_namePanel)
        m_namePanel->hide();
    if (m_closeButton)
        m_closeButton->hide();
    update();
    updateChrome();
}

void DesktopEditOverlay::showEvent(QShowEvent *event)
{
    if (m_screen)
        setGeometry(m_screen->geometry());
    QWidget::showEvent(event);
    positionToolbar();
    updateChrome();
}

void DesktopEditOverlay::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    positionToolbar();
    updateChrome();
}

QRect DesktopEditOverlay::localRect(const QRect &globalRect) const
{
    if (!m_screen)
        return globalRect;
    return globalRect.translated(-m_screen->geometry().topLeft());
}

QPointF DesktopEditOverlay::toGlobal(const QPointF &local) const
{
    if (!m_screen)
        return local;
    return local + QPointF(m_screen->geometry().topLeft());
}

int DesktopEditOverlay::widgetIndexAt(const QPoint &globalPos) const
{
    // 后加入的在更上层，命中检测从后往前
    for (int i = m_widgets.size() - 1; i >= 0; --i) {
        if (m_widgets.at(i).rect.contains(globalPos))
            return i;
    }
    return -1;
}

int DesktopEditOverlay::activeWidgetIndex() const
{
    return m_dragIndex >= 0 ? m_dragIndex : m_hoverIndex;
}

void DesktopEditOverlay::updateHover(const QPoint &globalPos)
{
    const int index = widgetIndexAt(globalPos);
    if (index == m_hoverIndex)
        return;

    m_hoverIndex = index;
    if (m_dragIndex < 0)
        setCursor(index >= 0 ? Qt::SizeAllCursor : Qt::ArrowCursor);
    update();
    updateChrome();
}

void DesktopEditOverlay::clampToScreen(QRect &rect) const
{
    if (!m_screen)
        return;
    const QRect screenRect = m_screen->geometry();
    int x = qBound(screenRect.left(), rect.left(), qMax(screenRect.left(), screenRect.right() - rect.width() + 1));
    int y = qBound(screenRect.top(), rect.top(), qMax(screenRect.top(), screenRect.bottom() - rect.height() + 1));
    rect.moveTo(x, y);
}

void DesktopEditOverlay::writePlacement(const WidgetInfo &widget)
{
    const QPointF center(widget.rect.x() + widget.rect.width() / 2.0,
                         widget.rect.y() + widget.rect.height() / 2.0);
    if (!WidgetInstances::writeCenter(widget.stateFile, center)) {
        if (!m_writeWarned) {
            m_writeWarned = true;
            qWarning() << "cannot write widget instance state:" << widget.stateFile;
        }
    }
}

void DesktopEditOverlay::positionToolbar()
{
    if (!m_toolbar)
        return;
    m_toolbar->adjustSize();
    const int x = (width() - m_toolbar->width()) / 2;
    m_toolbar->move(qMax(0, x), ToolbarTopMargin);
    m_toolbar->raise();
}

void DesktopEditOverlay::updateChrome()
{
    if (!m_namePanel || !m_closeButton)
        return;

    const int index = activeWidgetIndex();
    if (index < 0 || index >= m_widgets.size()) {
        m_namePanel->hide();
        m_closeButton->hide();
        return;
    }

    const QRect wr = localRect(m_widgets.at(index).rect);

    m_nameLabel->setText(m_widgets.at(index).name);
    m_namePanel->adjustSize();
    int nameX = wr.left() + ChromeMargin;
    int nameY = wr.top() - m_namePanel->height() - NameGap;
    if (nameY < 0)
        nameY = wr.top() + ChromeMargin;
    nameX = qBound(0, nameX, qMax(0, width() - m_namePanel->width()));
    nameY = qBound(0, nameY, qMax(0, height() - m_namePanel->height()));
    m_namePanel->move(nameX, nameY);
    m_namePanel->show();
    m_namePanel->raise();

    int closeX = wr.right() - ChromeMargin - m_closeButton->width() + 1;
    int closeY = wr.top() + ChromeMargin;
    closeX = qBound(0, closeX, qMax(0, width() - m_closeButton->width()));
    closeY = qBound(0, closeY, qMax(0, height() - m_closeButton->height()));
    m_closeButton->move(closeX, closeY);
    m_closeButton->show();
    m_closeButton->raise();

    if (m_toolbar)
        m_toolbar->raise();
}

void DesktopEditOverlay::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QColor accent = palette().color(QPalette::Highlight);

    auto roundedRect = [](const QRectF &r, qreal radius) {
        QPainterPath path;
        path.addRoundedRect(r, radius, radius);
        return path;
    };

    // 实例外框：平时虚线，悬停/拖动时高亮。
    // 工具条、组件名标签、移除按钮本身都是 DTK 原生控件，这里只画桌面上的框。
    for (int i = 0; i < m_widgets.size(); ++i) {
        const QRectF r = QRectF(localRect(m_widgets.at(i).rect)).adjusted(0.5, 0.5, -0.5, -0.5);
        const bool active = (i == m_dragIndex || i == m_hoverIndex);
        QColor fill = accent;
        fill.setAlpha(active ? 46 : 16);
        painter.setPen(Qt::NoPen);
        painter.setBrush(fill);
        painter.drawPath(roundedRect(r, WidgetRadius));

        QPen border(accent);
        border.setWidthF(active ? 2.5 : 2.0);
        if (!active)
            border.setStyle(Qt::DashLine);
        painter.setPen(border);
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(roundedRect(r, WidgetRadius));
    }
}

void DesktopEditOverlay::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }

    const QPointF globalPos = toGlobal(event->position());
    const int index = widgetIndexAt(globalPos.toPoint());
    if (index >= 0) {
        m_dragIndex = index;
        m_dragOffset = globalPos - QPointF(m_widgets.at(index).rect.topLeft());
        m_writeWarned = false;
        setFocus(Qt::MouseFocusReason);
        setCursor(Qt::ClosedHandCursor);
        update();
        updateChrome();
        event->accept();
        return;
    }

    QWidget::mousePressEvent(event);
}

void DesktopEditOverlay::mouseMoveEvent(QMouseEvent *event)
{
    const QPointF globalPos = toGlobal(event->position());
    if (m_dragIndex >= 0 && m_dragIndex < m_widgets.size()) {
        QRect rect = m_widgets.at(m_dragIndex).rect;
        rect.moveTopLeft((globalPos - m_dragOffset).toPoint());
        clampToScreen(rect);
        if (rect != m_widgets.at(m_dragIndex).rect) {
            m_widgets[m_dragIndex].rect = rect;
            // 与 plasmashell 一样由宿主持续下发位置；插件只负责应用
            writePlacement(m_widgets.at(m_dragIndex));
            Q_EMIT widgetMoved(m_widgets.at(m_dragIndex).id, rect);
            update();
            updateChrome();
        }
        event->accept();
        return;
    }

    updateHover(globalPos.toPoint());
    QWidget::mouseMoveEvent(event);
}

void DesktopEditOverlay::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_dragIndex >= 0) {
        if (m_dragIndex < m_widgets.size())
            writePlacement(m_widgets.at(m_dragIndex)); // 落点最终再写一次
        m_dragIndex = -1;
        updateHover(toGlobal(event->position()).toPoint());
        setCursor(m_hoverIndex >= 0 ? Qt::SizeAllCursor : Qt::ArrowCursor);
        updateChrome();
        update();
        event->accept();
        return;
    }

    QWidget::mouseReleaseEvent(event);
}

void DesktopEditOverlay::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        event->accept();
        Q_EMIT exitRequested();
        return;
    }
    QWidget::keyPressEvent(event);
}
