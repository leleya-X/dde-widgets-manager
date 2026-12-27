// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "desktopeditconfigpanel.h"

#include <QAbstractButton>
#include <QHBoxLayout>
#include <QLayout>
#include <QPainter>
#include <QPalette>

#include <DCommandLinkButton>
#include <DGuiApplicationHelper>

DWIDGET_USE_NAMESPACE
DGUI_USE_NAMESPACE

DesktopEditConfigPanel::DesktopEditConfigPanel(const QString &text, QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAttribute(Qt::WA_NoMousePropagation, true);
    setFocusPolicy(Qt::NoFocus);

    auto *layout = new QHBoxLayout(this);
    layout->setSizeConstraint(QLayout::SetFixedSize);

    // 按钮本身保持原来的“配置<组件名>”DTK DCommandLinkButton，不更换按钮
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
}

void DesktopEditConfigPanel::setPanelStyle(quint8 maskAlpha, int radius)
{
    m_maskAlpha = maskAlpha;
    m_radius = qMax(0, radius);
    update();
}

void DesktopEditConfigPanel::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    // 复刻 DBlurEffectWidget::AutoColor 的面板色：取窗口底色并做同样的
    // 明暗偏移，再使用管理器面板的透明度。这里只画底，不启用任何窗口模糊，
    // 避免此前子 DBlurEffectWidget 把整个全屏编辑层模糊的问题。
    QColor color = palette().color(QPalette::Window);
    const bool dark = DGuiApplicationHelper::toColorType(color)
            == DGuiApplicationHelper::DarkType;
    color = DGuiApplicationHelper::adjustColor(color, 0, 0, dark ? -10 : -5,
                                               0, 0, 0, 0);
    color.setAlpha(m_maskAlpha);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawRoundedRect(rect(), m_radius, m_radius);
}
