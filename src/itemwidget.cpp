// SPDX-FileCopyrightText: 2019 - 2026 UnionTech Software Technology Co., Ltd.
// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "itemwidget.h"
#include "constants.h"
#include "iconbutton.h"

#include <QPainter>
#include <QPainterPath>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QSignalBlocker>
#include <QMouseEvent>
#include <QApplication>
#include <QDrag>
#include <QMimeData>
#include <QPixmap>
#include "droptarget.h"
#include <DFontSizeManager>

#define HoverAlpha 200
#define UnHoverAlpha 80

ItemWidget::ItemWidget(QPointer<ItemData> data, QWidget *parent)
    : DWidget(parent)
    , m_data(data)
    , m_nameLabel(new DLabel(this))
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
    titleLayout->setSpacing(4);
    // “卸载”按钮与卡片左上角齐平，不再受标题区的左侧内边距影响
    titleLayout->setContentsMargins(0, 0, 10, 0);

    m_uninstallButton = new IconButton(tr("卸载"), titleWidget);
    m_uninstallButton->setBackOpacity(200);
    m_uninstallButton->setFocusPolicy(Qt::NoFocus);
    m_uninstallButton->setCursor(Qt::PointingHandCursor);
    m_uninstallButton->setAttribute(Qt::WA_NoMousePropagation, true);
    m_uninstallButton->setToolTip(tr("卸载插件包及桌面上的小组件"));
    titleLayout->addWidget(m_uninstallButton, 0, Qt::AlignTop | Qt::AlignLeft);
    titleLayout->addWidget(m_nameLabel, 1);

    titleWidget->setFixedHeight(ItemTitleHeight);

    m_nameLabel->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);
    m_nameLabel->setElideMode(Qt::ElideMiddle);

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
    m_contentLabel->setMouseTracking(true);
    m_statusLabel->setMouseTracking(true);

    DFontSizeManager::instance()->bind(m_nameLabel, DFontSizeManager::T4);
    DFontSizeManager::instance()->bind(m_contentLabel, DFontSizeManager::T8);
    DFontSizeManager::instance()->bind(m_statusLabel, DFontSizeManager::T8);

    // 鼠标事件统一由卡片本身接收，用于拖拽
    m_nameLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    m_contentLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    m_statusLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);
}

void ItemWidget::initData(QPointer<ItemData> data)
{
    if (!data)
        return;

    m_nameLabel->setText(data->title());
    m_contentLabel->setText(data->description());
    updateStatus();
}

void ItemWidget::initConnect()
{
    connect(m_uninstallButton, &IconButton::clicked, this, [this]() {
        if (m_data)
            Q_EMIT uninstallRequested(m_data->id);
    });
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

void ItemWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_pressPos = event->pos();
        m_dragging = false;
    }
    return DWidget::mousePressEvent(event);
}

void ItemWidget::mouseMoveEvent(QMouseEvent *event)
{
    if ((event->buttons() & Qt::LeftButton) && !m_dragging
        && (event->pos() - m_pressPos).manhattanLength() > QApplication::startDragDistance()) {
        m_dragging = true;
        startDrag();
    }
    return DWidget::mouseMoveEvent(event);
}

void ItemWidget::startDrag()
{
    if (!m_data)
        return;

    // 对照 dde-file-manager FileView::startDrag / CanvasView::startDrag：
    // QMimeData + 卡片截图 QPixmap + 中心热点 + drag->exec
    auto *mime = new QMimeData;
    mime->setData(DropTarget::mimeType(), m_data->id.toUtf8());
    mime->setData(QStringLiteral("application/x-dde-desktop-widget-path"), m_data->path.toUtf8());

    QPixmap pixmap = grab();
    if (!pixmap.isNull())
        pixmap = pixmap.scaled(160, 120, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    QDrag *drag = new QDrag(this);
    drag->setMimeData(mime);
    drag->setPixmap(pixmap);
    drag->setHotSpot(QPoint(pixmap.width() / 2, pixmap.height() / 2));

    Q_EMIT dragStarted();
    DropTarget::instance()->showForDrag();
    drag->exec(Qt::CopyAction, Qt::CopyAction);
    DropTarget::instance()->hideAfterDrag();
    m_dragging = false;
    Q_EMIT dragFinished();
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
