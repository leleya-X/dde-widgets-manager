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
#include <QPen>
#include <QPixmap>
#include <QResizeEvent>
#include "droptarget.h"
#include <DFontSizeManager>

#define HoverAlpha 200
#define UnHoverAlpha 80

class ItemPreviewLabel : public DLabel
{
public:
    explicit ItemPreviewLabel(QWidget *parent = nullptr)
        : DLabel(parent)
    {
        setAlignment(Qt::AlignCenter);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        setFocusPolicy(Qt::NoFocus);
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
    }

    void setSourcePixmap(const QPixmap &pixmap)
    {
        m_source = pixmap;
        updatePixmap();
    }

    QSize sizeHint() const override { return QSize(0, 0); }
    QSize minimumSizeHint() const override { return QSize(0, 0); }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        DLabel::resizeEvent(event);
        updatePixmap();
    }

private:
    void updatePixmap()
    {
        if (width() <= 0 || height() <= 0) {
            setPixmap(QPixmap());
            return;
        }
        if (m_source.isNull()) {
            QPixmap fallback(size());
            fallback.fill(Qt::transparent);
            QPainter painter(&fallback);
            painter.setRenderHint(QPainter::Antialiasing, true);

            const qreal w = width();
            const qreal h = height();
            const QRectF frame(w * 0.18, h * 0.18, w * 0.64, h * 0.64);
            QColor color = palette().color(QPalette::WindowText);
            color.setAlpha(65);
            QPen pen(color, qMax(1.0, h / 110.0));
            pen.setJoinStyle(Qt::RoundJoin);
            painter.setPen(pen);
            painter.setBrush(Qt::NoBrush);
            painter.drawRoundedRect(frame, h * 0.08, h * 0.08);

            QColor accent = palette().color(QPalette::Highlight);
            accent.setAlpha(75);
            painter.setPen(Qt::NoPen);
            painter.setBrush(accent);
            const qreal barHeight = qMax(2.0, h * 0.045);
            painter.drawRoundedRect(QRectF(frame.left() + w * 0.06,
                                          frame.top() + h * 0.14,
                                          w * 0.20, barHeight),
                                    barHeight / 2.0, barHeight / 2.0);
            painter.drawRoundedRect(QRectF(frame.left() + w * 0.06,
                                          frame.top() + h * 0.28,
                                          w * 0.34, barHeight),
                                    barHeight / 2.0, barHeight / 2.0);
            setPixmap(fallback);
            return;
        }
        setPixmap(m_source.scaled(size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }

    QPixmap m_source;
};

ItemWidget::ItemWidget(QPointer<ItemData> data, QWidget *parent)
    : DWidget(parent)
    , m_data(data)
    , m_nameLabel(new DLabel(this))
    , m_previewLabel(new ItemPreviewLabel(this))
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
    // 标题文字保留左侧内边距，“卸载”按钮贴卡片右上角
    titleLayout->setContentsMargins(10, 0, 0, 0);

    m_uninstallButton = new IconButton(tr("卸载"), titleWidget);
    m_uninstallButton->setBackOpacity(200);
    m_uninstallButton->setFocusPolicy(Qt::NoFocus);
    m_uninstallButton->setCursor(Qt::PointingHandCursor);
    m_uninstallButton->setAttribute(Qt::WA_NoMousePropagation, true);
    m_uninstallButton->setToolTip(tr("卸载插件包及桌面上的小组件"));
    titleLayout->addWidget(m_nameLabel, 1);
    titleLayout->addWidget(m_uninstallButton, 0, Qt::AlignTop | Qt::AlignRight);

    titleWidget->setFixedHeight(ItemTitleHeight);

    m_nameLabel->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);
    m_nameLabel->setElideMode(Qt::ElideMiddle);

    // 布局
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(0);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->addWidget(titleWidget, 0, Qt::AlignTop);

    // 描述和底部拖动提示由插件预览图替换
    auto *previewLayout = new QVBoxLayout;
    previewLayout->setContentsMargins(ContentMargin, ItemMargin, ContentMargin, ItemMargin);
    previewLayout->addWidget(m_previewLabel, 1);
    mainLayout->addLayout(previewLayout, 1);

    setHoverAlpha(HoverAlpha);
    setUnHoverAlpha(UnHoverAlpha);
    setRadius(8);

    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    m_nameLabel->setMouseTracking(true);

    DFontSizeManager::instance()->bind(m_nameLabel, DFontSizeManager::T4);

    // 鼠标事件统一由卡片本身接收，用于拖拽
    m_nameLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);
}

void ItemWidget::initData(QPointer<ItemData> data)
{
    if (!data)
        return;

    m_nameLabel->setText(data->title());
    if (data->source == QLatin1String("system"))
        m_uninstallButton->setToolTip(tr("此插件由软件包提供，卸载请删除对应的软件包"));
    else
        m_uninstallButton->setToolTip(tr("卸载插件包及桌面上的小组件"));
    QPixmap preview;
    if (!data->previewPath.isEmpty())
        preview.load(data->previewPath);
    m_previewLabel->setSourcePixmap(preview);
}

void ItemWidget::initConnect()
{
    connect(m_uninstallButton, &IconButton::clicked, this, [this]() {
        if (m_data)
            Q_EMIT uninstallRequested(m_data->id);
    });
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
