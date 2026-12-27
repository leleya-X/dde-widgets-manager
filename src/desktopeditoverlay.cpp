// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "desktopeditoverlay.h"

#include <QDebug>
#include <QFile>
#include <QFontMetrics>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QSaveFile>
#include <QScreen>
#include <QShowEvent>
#include <QWindow>
#include <QGuiApplication>

#include <dde-shell/dlayershellwindow.h>

namespace {
// 编辑层放在 LayerButtom：高于桌面图标画布/壁纸/小组件（LayerBackground），
// 低于普通应用窗口（layer-shell 语义：background < buttom < normal < top < overlay），
// 因此编辑桌面时不会挡住正在使用的应用窗口。
constexpr int ToolbarHeight = 44;
constexpr int ToolbarTopMargin = 16;
constexpr int ToolbarPadding = 16;
constexpr int ExitButtonWidth = 72;
constexpr int ExitButtonHeight = 30;
constexpr int ToolbarRadius = 22;
constexpr int WidgetRadius = 18;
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

    layerShell->setScreenConfiguration(ds::DLayerShellWindow::ScreenFromQWindow);
    using Anchors = ds::DLayerShellWindow::Anchors;
    layerShell->setAnchors(Anchors(ds::DLayerShellWindow::AnchorTop)
                           | ds::DLayerShellWindow::AnchorBottom
                           | ds::DLayerShellWindow::AnchorLeft
                           | ds::DLayerShellWindow::AnchorRight);
    layerShell->setLayer(ds::DLayerShellWindow::LayerButtom);
    layerShell->setExclusiveZone(0);
    layerShell->setKeyboardInteractivity(ds::DLayerShellWindow::KeyboardInteractivityOnDemand);
    layerShell->setScope(QStringLiteral("dde-plugin-manager/desktop-edit"));
}

void DesktopEditOverlay::setWidgets(const QList<WidgetInfo> &widgets)
{
    m_widgets = widgets;
    m_dragIndex = -1;
    m_hoverIndex = -1;
    m_exitHovered = false;
    update();
}

void DesktopEditOverlay::showEvent(QShowEvent *event)
{
    if (m_screen)
        setGeometry(m_screen->geometry());
    QWidget::showEvent(event);
    raise();
}

QRect DesktopEditOverlay::toolbarRect() const
{
    if (!m_screen)
        return QRect();

    const QRect screenRect = m_screen->geometry();
    QFont f = font();
    const QFontMetrics fm(f);
    const QString hint = tr("拖动桌面小组件调整位置");
    const int hintWidth = fm.horizontalAdvance(hint);
    const int width = qMax(260, ToolbarPadding * 2 + hintWidth + 16 + ExitButtonWidth);
    return QRect(screenRect.center().x() - width / 2,
                 screenRect.top() + ToolbarTopMargin,
                 width,
                 ToolbarHeight);
}

QRect DesktopEditOverlay::exitButtonRect() const
{
    const QRect bar = toolbarRect();
    return QRect(bar.right() - ToolbarPadding - ExitButtonWidth + 1,
                 bar.center().y() - ExitButtonHeight / 2,
                 ExitButtonWidth,
                 ExitButtonHeight);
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

void DesktopEditOverlay::updateHover(const QPoint &globalPos)
{
    const int index = widgetIndexAt(globalPos);
    const bool exitHovered = exitButtonRect().contains(globalPos);

    if (index != m_hoverIndex || exitHovered != m_exitHovered) {
        m_hoverIndex = index;
        m_exitHovered = exitHovered;
        if (m_dragIndex < 0)
            setCursor(index >= 0 ? Qt::SizeAllCursor
                                 : (exitHovered ? Qt::PointingHandCursor : Qt::ArrowCursor));
        update();
    }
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
    QJsonObject obj;
    QFile in(widget.placementFile);
    if (in.open(QIODevice::ReadOnly)) {
        obj = QJsonDocument::fromJson(in.readAll()).object();
        in.close();
    }
    // 旧版把编辑模式开关写在这里，现在编辑由管理器接管，清理掉这个遗留字段
    obj.remove(QStringLiteral("editMode"));
    obj.insert(QStringLiteral("x"), widget.rect.x() + widget.rect.width() / 2.0);
    obj.insert(QStringLiteral("y"), widget.rect.y() + widget.rect.height() / 2.0);

    QSaveFile out(widget.placementFile);
    if (!out.open(QIODevice::WriteOnly)) {
        if (!m_writeWarned) {
            m_writeWarned = true;
            qWarning() << "cannot write widget placement:" << widget.placementFile << out.errorString();
        }
        return;
    }
    out.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    if (!out.commit()) {
        if (!m_writeWarned) {
            m_writeWarned = true;
            qWarning() << "cannot commit widget placement:" << widget.placementFile << out.errorString();
        }
    }
}

void DesktopEditOverlay::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    const QColor accent = palette().color(QPalette::Highlight);
    const bool darkTheme = palette().color(QPalette::Window).lightness() < 128;

    auto roundedRect = [](const QRectF &r, qreal radius) {
        QPainterPath path;
        path.addRoundedRect(r, radius, radius);
        return path;
    };

    // 小组件外框：平时虚线，悬停/拖动时高亮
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

    // 当前悬停/拖动的小组件名字标签
    const int labelIndex = (m_dragIndex >= 0) ? m_dragIndex : m_hoverIndex;
    if (labelIndex >= 0 && labelIndex < m_widgets.size()) {
        const QRectF wr = QRectF(localRect(m_widgets.at(labelIndex).rect));
        const QString name = m_widgets.at(labelIndex).name;
        QFont labelFont = font();
        labelFont.setBold(true);
        const QFontMetrics fm(labelFont);
        const QSizeF labelSize(fm.horizontalAdvance(name) + 20, fm.height() + 8);
        QPointF pos(wr.left() + (wr.width() - labelSize.width()) / 2.0,
                    wr.top() - labelSize.height() - 6);
        if (pos.y() < 0)
            pos.setY(wr.top() + 8);
        const QRectF labelRect(pos, labelSize);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0, 0, 0, darkTheme ? 180 : 150));
        painter.drawPath(roundedRect(labelRect, labelSize.height() / 2.0));
        painter.setPen(Qt::white);
        painter.setFont(labelFont);
        painter.drawText(labelRect, Qt::AlignCenter, name);
    }

    // 顶部工具条（对应 KDE 桌面编辑模式的顶部工具栏）
    const QRect bar = localRect(toolbarRect());
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(32, 32, 32, 235));
    painter.drawPath(roundedRect(QRectF(bar), ToolbarRadius));

    QFont textFont = font();
    painter.setFont(textFont);
    painter.setPen(QColor(255, 255, 255, 230));
    const QRect hintRect = bar.adjusted(ToolbarPadding, 0, -(ToolbarPadding + ExitButtonWidth + 16), 0);
    painter.drawText(hintRect, Qt::AlignVCenter | Qt::AlignLeft, tr("拖动桌面小组件调整位置"));

    const QRect exitRect = localRect(exitButtonRect());
    QColor buttonColor = accent;
    if (m_exitHovered)
        buttonColor = buttonColor.lighter(115);
    painter.setPen(Qt::NoPen);
    painter.setBrush(buttonColor);
    painter.drawPath(roundedRect(QRectF(exitRect), ExitButtonHeight / 2.0));
    painter.setPen(Qt::white);
    QFont buttonFont = font();
    buttonFont.setBold(true);
    painter.setFont(buttonFont);
    painter.drawText(exitRect, Qt::AlignCenter, tr("完成"));
}

void DesktopEditOverlay::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }

    const QPointF globalPos = toGlobal(event->position());
    if (exitButtonRect().contains(globalPos.toPoint())) {
        event->accept();
        Q_EMIT exitRequested();
        return;
    }

    const int index = widgetIndexAt(globalPos.toPoint());
    if (index >= 0) {
        m_dragIndex = index;
        m_dragOffset = globalPos - QPointF(m_widgets.at(index).rect.topLeft());
        m_writeWarned = false;
        setFocus(Qt::MouseFocusReason);
        setCursor(Qt::ClosedHandCursor);
        update();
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
