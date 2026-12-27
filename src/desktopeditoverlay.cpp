// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "desktopeditoverlay.h"
#include "desktopeditconfigpanel.h"
#include "widgetinstance.h"

#include <QAbstractButton>
#include <QDebug>
#include <QFont>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QHideEvent>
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

DesktopEditOverlay::~DesktopEditOverlay()
{
    for (DesktopEditConfigPanel *panel : m_configPanels)
        delete panel;
    m_configPanels.clear();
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
    for (DesktopEditConfigPanel *panel : m_configPanels) {
        panel->hide();
        delete panel;
    }
    m_nameLabels.clear();
    m_closeButtons.clear();
    m_configPanels.clear();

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

        // 每个实例常驻的移除按钮：默认 DTK DIconButton（原生关闭图标，不做自定义底色）
        auto *button = new DIconButton(DStyle::SP_CloseButton, this);
        button->setFocusPolicy(Qt::NoFocus);
        button->setCursor(Qt::PointingHandCursor);
        button->setToolTip(tr("移除小组件"));
        connect(button, &QAbstractButton::clicked, this, [this, id = widget.id](bool) {
            Q_EMIT removeRequested(id);
        });
        m_closeButtons.append(button);

        // 每个实例的设置入口：框体是独立的顶层 DBlurEffectWidget 小窗口（与顶部
        // “完成”工具条同材质），内部仍然使用原来的 DTK DCommandLinkButton
        const QString displayName = widget.name.isEmpty() ? widget.id : widget.name;
        auto *configPanel = new DesktopEditConfigPanel(m_screen,
                                                       tr("配置%1").arg(displayName),
                                                       widget.id);
        configPanel->setPanelStyle(m_panelMaskAlpha, m_panelRadius);
        connect(configPanel, &DesktopEditConfigPanel::configureRequested, this,
                [this, id = widget.id]() {
            // 设置窗口是普通顶层窗口；配置框是 LayerOverlay 顶层面板，先隐藏，
            // 避免它一直压在设置窗口上面；设置窗口关闭后再恢复显示。
            setConfigPanelsSuppressed(true);
            Q_EMIT configureRequested(id);
            setConfigPanelsSuppressed(false);
        });
        m_configPanels.append(configPanel);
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

void DesktopEditOverlay::setPanelStyle(quint8 maskAlpha, int radius)
{
    m_panelMaskAlpha = maskAlpha;
    m_panelRadius = qMax(0, radius);
    for (DesktopEditConfigPanel *panel : m_configPanels)
        panel->setPanelStyle(m_panelMaskAlpha, m_panelRadius);
}

void DesktopEditOverlay::setConfigPanelsSuppressed(bool suppressed)
{
    m_configPanelsSuppressed = suppressed;
    updateChrome();
}

void DesktopEditOverlay::showEvent(QShowEvent *event)
{
    if (m_screen)
        setGeometry(m_screen->geometry());
    QWidget::showEvent(event);
    updateChrome();
}

void DesktopEditOverlay::hideEvent(QHideEvent *event)
{
    for (DesktopEditConfigPanel *panel : m_configPanels)
        panel->hide();
    QWidget::hideEvent(event);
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
        if (i >= m_nameLabels.size() || i >= m_closeButtons.size()
                || i >= m_configPanels.size())
            break;

        const QRect wr = localRect(m_widgets.at(i).rect);

        DLabel *label = m_nameLabels.at(i);
        label->adjustSize();
        const int labelMargin = QFontMetrics(label->font()).height() / 4;

        DesktopEditConfigPanel *configPanel = m_configPanels.at(i);
        const QSize configSize = configPanel->sizeHint();

        int configX = wr.x() + (wr.width() - configSize.width()) / 2;
        int configY = wr.y() + wr.height() + labelMargin;
        bool configAbove = false;
        if (configY + configSize.height() > height()) {
            const int aboveY = wr.y() - configSize.height() - labelMargin;
            if (aboveY >= 0) {
                configY = aboveY;
                configAbove = true;
            } else {
                // 上下都放不下时退到组件底部内侧
                configY = wr.y() + wr.height() - configSize.height() - labelMargin;
            }
        }
        configX = qBound(0, configX, qMax(0, width() - configSize.width()));
        configY = qBound(0, configY, qMax(0, height() - configSize.height()));

        int nameX = wr.x() + labelMargin;
        int nameY = wr.y() - label->height() - labelMargin;
        if (configAbove) {
            // “配置XXX”占用了组件上方时，名称标签继续放在它上方；仍放不下则收进组件顶部
            nameY = configY - label->height() - labelMargin;
            if (nameY < 0)
                nameY = wr.y() + labelMargin;
        } else if (nameY < 0) {
            nameY = wr.y() + labelMargin;
        }
        nameX = qBound(0, nameX, qMax(0, width() - label->width()));
        nameY = qBound(0, nameY, qMax(0, height() - label->height()));
        label->move(nameX, nameY);
        label->show();
        label->raise();

        // 配置框和顶部“完成”工具条一样是独立的小顶层窗口；这里只设置它在当前
        // 屏幕上的位置。设置窗口打开期间先隐藏，避免压在标准对话框上。
        configPanel->setTargetPosition(QPoint(configX, configY));
        if (!isVisible() || m_configPanelsSuppressed) {
            configPanel->hide();
        } else {
            configPanel->show();
        }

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
