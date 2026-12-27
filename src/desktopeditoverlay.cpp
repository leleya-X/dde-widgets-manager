// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "desktopeditoverlay.h"
#include "widgetinstance.h"

#include <QAbstractButton>
#include <QDebug>
#include <QFont>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPalette>
#include <QResizeEvent>
#include <QScreen>
#include <QShowEvent>
#include <QWindow>

#include <DFontSizeManager>
#include <DStyle>

#include <dde-shell/dlayershellwindow.h>

DWIDGET_USE_NAMESPACE

namespace {
// 编辑层放在 LayerButtom：高于桌面图标画布/壁纸/小组件（LayerBackground），
// 低于普通应用窗口（layer-shell 语义：background < buttom < normal < top < overlay），
// 因此编辑桌面时不会挡住正在使用的应用窗口。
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
    for (DLabel *label : m_nameLabels) {
        label->hide();
        label->deleteLater();
    }
    for (DIconButton *button : m_closeButtons) {
        button->hide();
        button->deleteLater();
    }
    m_nameLabels.clear();
    m_closeButtons.clear();

    for (const WidgetInfo &widget : m_widgets) {
        // 每个实例常驻的原生名字标签：普通 DTK DLabel，工具提示配色，不转发鼠标
        auto *label = new DLabel(this);
        label->setText(widget.name);
        label->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        label->setFocusPolicy(Qt::NoFocus);
        label->setAutoFillBackground(true);
        label->setBackgroundRole(QPalette::ToolTipBase);
        label->setForegroundRole(QPalette::ToolTipText);
        label->setAlignment(Qt::AlignCenter);
        DFontSizeManager::instance()->bind(label, DFontSizeManager::T8, QFont::Medium);
        label->setMargin(QFontMetrics(label->font()).height() / 4);
        m_nameLabels.append(label);

        // 每个实例常驻的移除按钮：DTK 原生 DIconButton（圆形红底 + 原生关闭图标）
        auto *button = new DIconButton(DStyle::SP_CloseButton, this);
        button->setFocusPolicy(Qt::NoFocus);
        button->setCursor(Qt::PointingHandCursor);
        button->setToolTip(tr("移除小组件"));
        button->setEnabledCircle(true);
        button->setBackgroundRole(QPalette::Highlight);
        QPalette palette = button->palette();
        palette.setColor(QPalette::Highlight, QColor(0xda, 0x36, 0x33));
        palette.setColor(QPalette::HighlightedText, Qt::white);
        button->setPalette(palette);
        connect(button, &QAbstractButton::clicked, this, [this, id = widget.id](bool) {
            Q_EMIT removeRequested(id);
        });
        m_closeButtons.append(button);
    }
}

void DesktopEditOverlay::setWidgets(const QList<WidgetInfo> &widgets)
{
    m_widgets = widgets;
    m_dragIndex = -1;
    m_hoverIndex = -1;
    m_writeWarned = false;
    rebuildChrome();
    updateChrome();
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
    if (index == m_hoverIndex)
        return;

    m_hoverIndex = index;
    if (m_dragIndex < 0)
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

void DesktopEditOverlay::updateChrome()
{
    for (int i = 0; i < m_widgets.size(); ++i) {
        if (i >= m_nameLabels.size() || i >= m_closeButtons.size())
            break;

        const QRect wr = localRect(m_widgets.at(i).rect);

        DLabel *label = m_nameLabels.at(i);
        label->adjustSize();
        const int labelMargin = QFontMetrics(label->font()).height() / 4;
        int nameX = wr.x() + labelMargin;
        int nameY = wr.y() - label->height() - labelMargin;
        if (nameY < 0)
            nameY = wr.y() + labelMargin;
        nameX = qBound(0, nameX, qMax(0, width() - label->width()));
        nameY = qBound(0, nameY, qMax(0, height() - label->height()));
        label->move(nameX, nameY);
        label->show();
        label->raise();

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
