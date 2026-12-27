// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef DESKTOPEDITOVERLAY_H
#define DESKTOPEDITOVERLAY_H

#include <QList>
#include <QPointF>
#include <QRect>
#include <QWidget>

class QScreen;

/*!
 * \brief 桌面编辑模式的输入层（对应 KDE Plasma 桌面编辑模式里的 containment）。
 *
 * 小组件（dde-shell 插件）是独立进程的 layer-shell 窗口，自己保持点击穿透；
 * 进入编辑模式后由本窗口以 LayerButtom 层盖住桌面，统一接收拖动，并把新位置
 * 写回插件的 placement.json，由插件应用。这样组件本身不承担任何编辑/拖动逻辑。
 */
class DesktopEditOverlay : public QWidget
{
    Q_OBJECT
public:
    struct WidgetInfo {
        QString id;
        QString name;
        QString placementFile; // 绝对路径
        QRect rect;            // 全局坐标（逻辑像素）
    };

    explicit DesktopEditOverlay(QScreen *screen, QWidget *parent = nullptr);

    QScreen *targetScreen() const { return m_screen; }
    void setWidgets(const QList<WidgetInfo> &widgets);

Q_SIGNALS:
    void exitRequested();
    void widgetMoved(const QString &id, const QRect &rect);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    QRect toolbarRect() const;
    QRect exitButtonRect() const;
    QRect localRect(const QRect &globalRect) const;
    QPointF toGlobal(const QPointF &local) const;
    int widgetIndexAt(const QPoint &globalPos) const;
    void updateHover(const QPoint &globalPos);
    void clampToScreen(QRect &rect) const;
    void writePlacement(const WidgetInfo &widget);
    void setupLayerShell();

    QScreen *m_screen = nullptr;
    QList<WidgetInfo> m_widgets;
    int m_hoverIndex = -1;
    int m_dragIndex = -1;
    QPointF m_dragOffset;
    bool m_exitHovered = false;
    bool m_writeWarned = false;
};

#endif // DESKTOPEDITOVERLAY_H
