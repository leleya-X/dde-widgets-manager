// SPDX-FileCopyrightText: 2019 - 2026 UnionTech Software Technology Co., Ltd.
// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "itemwidget.h"
#include "constants.h"

#include <QPainter>
#include <QPainterPath>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QSignalBlocker>
#include <DFontSizeManager>

#define HoverAlpha 200
#define UnHoverAlpha 80

ItemWidget::ItemWidget(QPointer<ItemData> data, QWidget *parent)
    : DWidget(parent)
    , m_data(data)
    , m_nameLabel(new DLabel(this))
    , m_timeLabel(new DLabel(this))
    , m_switch(new DSwitchButton(this))
    , m_contentLabel(new DLabel(this))
    , m_statusLabel(new DLabel(this))
{
    initUI();
    initData(m_data);
    initConnect();
}

void ItemWidget::initUI()
{
    // 标题区域（与剪切板 ItemWidget 相同的布局参数）
    QWidget *titleWidget = new QWidget;
    QHBoxLayout *titleLayout = new QHBoxLayout(titleWidget);
    titleLayout->setSpacing(0);
    titleLayout->setContentsMargins(10, 0, 10, 0);
    titleLayout->addWidget(m_nameLabel, 1);
    titleLayout->addWidget(m_timeLabel);
    titleLayout->addWidget(m_switch);

    titleWidget->setFixedHeight(ItemTitleHeight);

    m_nameLabel->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);
    m_nameLabel->setElideMode(Qt::ElideMiddle);
    m_timeLabel->setAlignment(Qt::AlignVCenter | Qt::AlignRight);

    m_switch->setFixedSize(QSize(ItemTitleHeight, ItemTitleHeight) * 2 / 3);
    m_switch->setCheckable(true);

    // 布局
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(0);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->addWidget(titleWidget, 0, Qt::AlignTop);

    QHBoxLayout *layout = new QHBoxLayout;
    layout->setContentsMargins(ContentMargin, 0, ContentMargin, 0);
    layout->addWidget(m_contentLabel, 0, Qt::AlignCenter);
    mainLayout->addLayout(layout, 0);
    mainLayout->addWidget(m_statusLabel, 0, Qt::AlignBottom);

    m_contentLabel->setAlignment(Qt::AlignCenter);
    m_contentLabel->setWordWrap(true);
    m_statusLabel->setFixedHeight(ItemStatusBarHeight);
    m_statusLabel->setAlignment(Qt::AlignCenter);

    setHoverAlpha(HoverAlpha);
    setUnHoverAlpha(UnHoverAlpha);
    setRadius(8);

    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    m_nameLabel->setMouseTracking(true);
    m_timeLabel->setMouseTracking(true);
    m_switch->setMouseTracking(true);
    m_contentLabel->setMouseTracking(true);
    m_statusLabel->setMouseTracking(true);

    DFontSizeManager::instance()->bind(m_nameLabel, DFontSizeManager::T4);
    DFontSizeManager::instance()->bind(m_timeLabel, DFontSizeManager::T8);
    DFontSizeManager::instance()->bind(m_contentLabel, DFontSizeManager::T8);
    DFontSizeManager::instance()->bind(m_statusLabel, DFontSizeManager::T8);
}

void ItemWidget::initData(QPointer<ItemData> data)
{
    if (!data)
        return;

    m_nameLabel->setText(data->title());
    m_timeLabel->setText(data->version.isEmpty() ? QString()
                                                  : QStringLiteral("v") + data->version);
    m_contentLabel->setText(data->description());

    const bool toggleVisible = !data->isRoot;
    m_switch->setVisible(toggleVisible);
    m_switch->setEnabled(toggleVisible);
    m_switch->setChecked(data->enabled);
    updateStatus();
}

void ItemWidget::initConnect()
{
    connect(m_switch, &QAbstractButton::toggled, this, &ItemWidget::onSwitchToggled);
    if (m_data) {
        connect(m_data, &ItemData::enabledChanged, this, &ItemWidget::onEnabledChanged);
    }
}

void ItemWidget::onSwitchToggled(bool checked)
{
    if (m_data) {
        m_data->setEnabled(checked);
    }
    updateStatus();
}

void ItemWidget::onEnabledChanged(bool enabled)
{
    {
        QSignalBlocker blocker(m_switch);
        m_switch->setChecked(enabled);
    }
    updateStatus();
}

void ItemWidget::updateStatus()
{
    if (!m_data)
        return;
    m_statusLabel->setText(m_data->statusText());
}

const QPointer<ItemData> ItemWidget::itemData()
{
    return m_data;
}

int ItemWidget::hoverAlpha() const
{
    return m_hoverAlpha;
}

void ItemWidget::setHoverAlpha(int alpha)
{
    m_hoverAlpha = alpha;
    update();
}

int ItemWidget::unHoverAlpha() const
{
    return m_unHoverAlpha;
}

void ItemWidget::setUnHoverAlpha(int alpha)
{
    m_unHoverAlpha = alpha;
    update();
}

void ItemWidget::setRadius(int radius)
{
    m_radius = radius;
    update();
}

void ItemWidget::onHoverStateChanged(bool hover)
{
    m_havor = hover;
    update();
}

void ItemWidget::enterEvent(QEnterEvent *event)
{
    onHoverStateChanged(true);
    return DWidget::enterEvent(event);
}

void ItemWidget::leaveEvent(QEvent *event)
{
    onHoverStateChanged(false);
    return DWidget::leaveEvent(event);
}

void ItemWidget::focusInEvent(QFocusEvent *event)
{
    if (isEnabled()) {
        Q_EMIT hoverStateChanged(true);
        onHoverStateChanged(true);
    }
    return DWidget::focusInEvent(event);
}

void ItemWidget::focusOutEvent(QFocusEvent *event)
{
    if (isEnabled()) {
        Q_EMIT hoverStateChanged(false);
        onHoverStateChanged(false);
    }
    return DWidget::focusOutEvent(event);
}

void ItemWidget::paintEvent(QPaintEvent *event)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    QPalette pe = this->palette();
    QColor c = pe.color(QPalette::Base);

    QPen borderPen;
    borderPen.setColor(Qt::transparent);
    painter.setPen(borderPen);

    // 裁剪绘制区域
    QPainterPath path;
    path.addRoundedRect(rect(), m_radius, m_radius);
    painter.setClipPath(path);

    // 绘制标题区域
    QColor brushColor(c);
    brushColor.setAlpha(80);
    painter.setBrush(brushColor);
    painter.drawRect(QRect(0, 0, width(), ItemTitleHeight));

    // 绘制背景
    brushColor.setAlpha(m_havor ? m_hoverAlpha : m_unHoverAlpha);
    painter.setBrush(brushColor);
    painter.drawRect(rect());

    return DWidget::paintEvent(event);
}
