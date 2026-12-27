// SPDX-FileCopyrightText: 2019 - 2026 UnionTech Software Technology Co., Ltd.
// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef ITEMBASEWIDGET_H
#define ITEMBASEWIDGET_H
#include <DWidget>
#include <DLabel>
#include <DSwitchButton>

#include <QDateTime>
#include <QPointer>

#include "itemdata.h"

DWIDGET_USE_NAMESPACE

/*!
 * \~chinese \class ItemWidget
 * \~chinese \brief 基于 dde-clipboard 的 ItemWidget 改造：保留标题区/内容区/状态栏/
 * 圆角与悬停透明度绘制，仅把卡片内容换成插件信息，右侧操作改为启用开关。
 */
class ItemWidget : public DWidget
{
    Q_OBJECT
    Q_PROPERTY(double opacity READ getOpacity WRITE setOpacity)
public:
    ItemWidget(QPointer<ItemData> data, QWidget *parent = nullptr);

    int hoverAlpha() const;
    void setHoverAlpha(int alpha);

    int unHoverAlpha() const;
    void setUnHoverAlpha(int alpha);

    int radius() { return m_radius; }
    void setRadius(int radius);

    const QPointer<ItemData> itemData();
    void setOpacity(double) {}

    bool closeButtonHasFocus() const { return false; }
    void setCloseButtonFocusState(bool) {}

Q_SIGNALS:
    void hideWindow();
    void hoverStateChanged(bool);

public Q_SLOTS:
    void onHoverStateChanged(bool hover);

private Q_SLOTS:
    void onSwitchToggled(bool checked);
    void onEnabledChanged(bool enabled);

private:
    void initUI();
    void initData(QPointer<ItemData> data);
    void initConnect();
    void updateStatus();
    double getOpacity() const { return 0.0; }

    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void focusInEvent(QFocusEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;

private:
    QPointer<ItemData> m_data;

    // title（对照剪切板：名称 + 时间 + 关闭按钮，这里为名称 + 版本 + 开关）
    DLabel *m_nameLabel = nullptr;
    DLabel *m_timeLabel = nullptr;
    DSwitchButton *m_switch = nullptr;

    // content / status
    DLabel *m_contentLabel = nullptr;
    DLabel *m_statusLabel = nullptr;

    int m_radius = 8;
    int m_hoverAlpha = 200;
    int m_unHoverAlpha = 80;
    bool m_havor = false;
};

#endif // ITEMBASEWIDGET_H
