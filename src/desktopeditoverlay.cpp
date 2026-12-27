// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "desktopeditoverlay.h"
#include "desktopeditconfigpanel.h"
#include "widgetinstance.h"

#include <QAbstractButton>
#include <QDebug>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QResizeEvent>
#include <QScreen>
#include <QShowEvent>
#include <QWindow>

#include <DStyle>

#include <dde-shell/dlayershellwindow.h>

DWIDGET_USE_NAMESPACE

namespace {
// 编辑层放在 LayerButtom：高于桌面图标画布/壁纸/点击穿透小组件（LayerBackground），
// 与交互型小组件同层；进入编辑模式时先同步实例、再创建并显示编辑层，所以编辑层
// 位于交互组件之上。它仍低于普通应用窗口（background < buttom < normal < top < overlay），
// 因此编辑桌面时不会挡住正在使用的应用窗口。

constexpr int ResizeLeft = 0x1;
constexpr int ResizeTop = 0x2;
constexpr int ResizeRight = 0x4;
constexpr int ResizeBottom = 0x8;

Qt::CursorShape cursorForResizeEdges(int edges)
{
    const bool left = edges & ResizeLeft;
    const bool top = edges & ResizeTop;
    const bool right = edges & ResizeRight;
    const bool bottom = edges & ResizeBottom;
    if ((left && top) || (right && bottom))
        return Qt::SizeFDiagCursor;
    if ((right && top) || (left && bottom))
        return Qt::SizeBDiagCursor;
    if (left || right)
        return Qt::SizeHorCursor;
    if (top || bottom)
        return Qt::SizeVerCursor;
    return Qt::ArrowCursor;
}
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

void DesktopEditOverlay::rebuildChrome()
{
    for (DIconButton *button : m_closeButtons) {
        button->hide();
        button->deleteLater();
    }
    for (DesktopEditConfigPanel *panel : m_configPanels) {
        panel->hide();
        panel->deleteLater();
    }
    m_closeButtons.clear();
    m_configPanels.clear();

    for (const WidgetInfo &widget : m_widgets) {
        // 每个实例常驻的移除按钮：默认 DTK DIconButton（原生关闭图标，不做自定义底色）
        auto *button = new DIconButton(DStyle::SP_CloseButton, this);
        button->setFocusPolicy(Qt::NoFocus);
        button->setCursor(Qt::PointingHandCursor);
        button->setToolTip(tr("移除小组件"));
        connect(button, &QAbstractButton::clicked, this, [this, id = widget.id](bool) {
            Q_EMIT removeRequested(id);
        });
        m_closeButtons.append(button);

        // 每个实例的设置入口：外框和 X 按钮一样是本编辑层的子控件，只模仿顶部
        // “完成”工具条的面板外观；内部仍然使用原来的 DTK DCommandLinkButton
        const QString displayName = widget.name.isEmpty() ? widget.id : widget.name;
        auto *configPanel = new DesktopEditConfigPanel(tr("配置%1").arg(displayName), this);
        configPanel->setPanelStyle(m_panelMaskAlpha, m_panelRadius);
        connect(configPanel, &DesktopEditConfigPanel::configureRequested, this,
                [this, id = widget.id]() {
            Q_EMIT configureRequested(id);
        });
        m_configPanels.append(configPanel);
    }
}

void DesktopEditOverlay::setWidgets(const QList<WidgetInfo> &widgets)
{
    m_widgets = widgets;
    m_dragIndex = -1;
    m_resizeIndex = -1;
    m_resizeEdges = 0;
    m_writeWarned = false;
    rebuildChrome();
    updateChrome();
}

void DesktopEditOverlay::setPanelStyle(quint8 maskAlpha, int radius)
{
    m_panelMaskAlpha = maskAlpha;
    m_panelRadius = qMax(0, radius);
    for (DesktopEditConfigPanel *panel : m_configPanels)
        panel->setPanelStyle(m_panelMaskAlpha, m_panelRadius);
}

void DesktopEditOverlay::showEvent(QShowEvent *event)
{
    if (m_screen)
        setGeometry(m_screen->geometry());
    QWidget::showEvent(event);
    updateChrome();
}

void DesktopEditOverlay::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateChrome();
}

void DesktopEditOverlay::paintEvent(QPaintEvent *event)
{
    QWidget::paintEvent(event);

    if (m_widgets.isEmpty())
        return;

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QFontMetrics fm = fontMetrics();
    const int step = qMax(2, fm.height() / 5);
    const int inset = qMax(4, fm.height() / 3);
    QColor color = palette().color(QPalette::WindowText);
    color.setAlpha(160);
    QPen pen(color, qMax(1.0, fm.height() / 14.0));
    pen.setCapStyle(Qt::RoundCap);
    painter.setPen(pen);

    for (const WidgetInfo &widget : m_widgets) {
        const QRect wr = localRect(widget.rect);
        const QPoint corner(wr.right() - inset, wr.bottom() - inset);
        for (int i = 1; i <= 3; ++i) {
            painter.drawLine(corner.x() - i * step, corner.y(),
                             corner.x(), corner.y() - i * step);
        }
    }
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

int DesktopEditOverlay::resizeEdgesForWidget(int index, const QPoint &globalPos) const
{
    if (index < 0 || index >= m_widgets.size())
        return 0;

    const QRect &rect = m_widgets.at(index).rect;
    const QPoint local = globalPos - rect.topLeft();
    const int band = qMax(1, fontMetrics().height() / 2);
    const int bandX = qMin(band, qMax(1, rect.width() / 3));
    const int bandY = qMin(band, qMax(1, rect.height() / 3));

    int edges = 0;
    if (local.x() <= bandX)
        edges |= ResizeLeft;
    if (local.x() >= rect.width() - bandX)
        edges |= ResizeRight;
    if (local.y() <= bandY)
        edges |= ResizeTop;
    if (local.y() >= rect.height() - bandY)
        edges |= ResizeBottom;
    return edges;
}

QRect DesktopEditOverlay::resizedRect(int index, int edges, const QPointF &globalPos) const
{
    if (index < 0 || index >= m_widgets.size())
        return {};

    const WidgetInfo &widget = m_widgets.at(index);
    const QRect start = m_resizeStartRect;
    const QRect screenRect = m_screen ? m_screen->geometry() : start;
    const int dx = qRound(globalPos.x() - m_resizeStartGlobal.x());
    const int dy = qRound(globalPos.y() - m_resizeStartGlobal.y());

    int left = start.left();
    int top = start.top();
    int right = start.right();
    int bottom = start.bottom();

    const int minWidth = qMax(1, widget.minimumSize.width());
    const int minHeight = qMax(1, widget.minimumSize.height());
    const int maxWidth = qMax(minWidth, screenRect.width());
    const int maxHeight = qMax(minHeight, screenRect.height());

    if (edges & ResizeLeft) {
        left += dx;
        left = qMax(left, screenRect.left());
        left = qMax(left, right - maxWidth + 1);
        left = qMin(left, right - minWidth + 1);
    } else if (edges & ResizeRight) {
        right += dx;
        right = qMin(right, screenRect.right());
        right = qMin(right, left + maxWidth - 1);
        right = qMax(right, left + minWidth - 1);
    }

    if (edges & ResizeTop) {
        top += dy;
        top = qMax(top, screenRect.top());
        top = qMax(top, bottom - maxHeight + 1);
        top = qMin(top, bottom - minHeight + 1);
    } else if (edges & ResizeBottom) {
        bottom += dy;
        bottom = qMin(bottom, screenRect.bottom());
        bottom = qMin(bottom, top + maxHeight - 1);
        bottom = qMax(bottom, top + minHeight - 1);
    }

    return QRect(QPoint(left, top), QPoint(right, bottom));
}

void DesktopEditOverlay::updateHover(const QPoint &globalPos)
{
    const int index = widgetIndexAt(globalPos);
    const int edges = index >= 0 ? resizeEdgesForWidget(index, globalPos) : 0;
    if (m_dragIndex >= 0 || m_resizeIndex >= 0)
        return;
    if (edges)
        setCursor(cursorForResizeEdges(edges));
    else
        setCursor(index >= 0 ? Qt::SizeAllCursor : Qt::ArrowCursor);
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

void DesktopEditOverlay::writeGeometry(const WidgetInfo &widget)
{
    if (!WidgetInstances::writeGeometry(widget.stateFile, widget.rect)) {
        if (!m_writeWarned) {
            m_writeWarned = true;
            qWarning() << "cannot write widget geometry:" << widget.stateFile;
        }
    }
}

void DesktopEditOverlay::updateChrome()
{
    for (int i = 0; i < m_widgets.size(); ++i) {
        if (i >= m_closeButtons.size() || i >= m_configPanels.size())
            break;

        const QRect wr = localRect(m_widgets.at(i).rect);

        DesktopEditConfigPanel *configPanel = m_configPanels.at(i);
        configPanel->resize(configPanel->sizeHint());
        const QSize configSize = configPanel->sizeHint();
        const int panelMargin = configPanel->fontMetrics().height() / 4;

        int configX = wr.x() + (wr.width() - configSize.width()) / 2;
        int configY = wr.y() + wr.height() + panelMargin;
        if (configY + configSize.height() > height()) {
            const int aboveY = wr.y() - configSize.height() - panelMargin;
            if (aboveY >= 0)
                configY = aboveY;
            else
                // 上下都放不下时退到组件底部内侧
                configY = wr.y() + wr.height() - configSize.height() - panelMargin;
        }
        configX = qBound(0, configX, qMax(0, width() - configSize.width()));
        configY = qBound(0, configY, qMax(0, height() - configSize.height()));

        configPanel->move(configX, configY);
        configPanel->show();
        configPanel->raise();

        DIconButton *button = m_closeButtons.at(i);
        // 关键：按钮现在是自适应尺寸，必须先把尺寸落到 sizeHint 再算位置。
        // DIconButton 在 ShowToParent 时会 resize 到 sizeHint；如果这里读的是 show 前的
        // 默认高度/宽度，删除一个实例重建 chrome 后剩余 X 的位置就会整体偏移。
        button->resize(button->sizeHint());
        const int buttonMargin = button->height() / 4;
        int closeX = wr.x() + wr.width() - buttonMargin - button->width();
        int closeY = wr.y() + buttonMargin;
        closeX = qBound(0, closeX, qMax(0, width() - button->width()));
        closeY = qBound(0, closeY, qMax(0, height() - button->height()));
        button->move(closeX, closeY);
        button->show();
        button->raise();
    }
    update();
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
        const int edges = resizeEdgesForWidget(index, globalPos.toPoint());
        if (edges) {
            m_dragIndex = -1;
            m_resizeIndex = index;
            m_resizeEdges = edges;
            m_resizeStartRect = m_widgets.at(index).rect;
            m_resizeStartGlobal = globalPos;
            m_writeWarned = false;
            setFocus(Qt::MouseFocusReason);
            setCursor(cursorForResizeEdges(edges));
            event->accept();
            return;
        }
        m_resizeIndex = -1;
        m_resizeEdges = 0;
        m_dragIndex = index;
        m_dragOffset = globalPos - QPointF(m_widgets.at(index).rect.topLeft());
        m_writeWarned = false;
        setFocus(Qt::MouseFocusReason);
        setCursor(Qt::ClosedHandCursor);
        updateChrome();
        event->accept();
        return;
    }

    QWidget::mousePressEvent(event);
}

void DesktopEditOverlay::mouseMoveEvent(QMouseEvent *event)
{
    const QPointF globalPos = toGlobal(event->position());
    if (m_resizeIndex >= 0 && m_resizeIndex < m_widgets.size()) {
        const QRect rect = resizedRect(m_resizeIndex, m_resizeEdges, globalPos);
        if (rect != m_widgets.at(m_resizeIndex).rect) {
            m_widgets[m_resizeIndex].rect = rect;
            writeGeometry(m_widgets.at(m_resizeIndex));
            updateChrome();
        }
        event->accept();
        return;
    }

    if (m_dragIndex >= 0 && m_dragIndex < m_widgets.size()) {
        QRect rect = m_widgets.at(m_dragIndex).rect;
        rect.moveTopLeft((globalPos - m_dragOffset).toPoint());
        clampToScreen(rect);
        if (rect != m_widgets.at(m_dragIndex).rect) {
            m_widgets[m_dragIndex].rect = rect;
            // 与 plasmashell 一样由宿主持续下发位置；插件只负责应用
            writePlacement(m_widgets.at(m_dragIndex));
            Q_EMIT widgetMoved(m_widgets.at(m_dragIndex).id, rect);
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
    if (event->button() == Qt::LeftButton && m_resizeIndex >= 0) {
        if (m_resizeIndex < m_widgets.size())
            writeGeometry(m_widgets.at(m_resizeIndex)); // 尺寸/中心最终再写一次
        m_resizeIndex = -1;
        m_resizeEdges = 0;
        updateHover(toGlobal(event->position()).toPoint());
        updateChrome();
        event->accept();
        return;
    }

    if (event->button() == Qt::LeftButton && m_dragIndex >= 0) {
        if (m_dragIndex < m_widgets.size())
            writePlacement(m_widgets.at(m_dragIndex)); // 落点最终再写一次
        m_dragIndex = -1;
        updateHover(toGlobal(event->position()).toPoint());
        updateChrome();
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
