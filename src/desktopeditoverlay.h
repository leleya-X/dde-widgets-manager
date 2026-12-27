// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef DESKTOPEDITOVERLAY_H
#define DESKTOPEDITOVERLAY_H

#include <DBlurEffectWidget>
#include <DLabel>
#include <DSuggestButton>
#include <DWindowCloseButton>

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
 * 写回该实例的状态文件，由插件应用。这样组件本身不承担任何编辑/拖动逻辑。
 *
 * 编辑层的界面元素（工具条、组件名标签、移除按钮）全部使用 DTK 原生控件：
 * - 工具条/名标签使用 DBlurEffectWidget，BehindWindowBlend + AutoColor，
 *   与右侧管理器面板同一材质；
 * - 按钮使用 DSuggestButton / DWindowCloseButton；
 * - 文字使用 DLabel。
 */
class DesktopEditOverlay : public QWidget
{
    Q_OBJECT
public:
    struct WidgetInfo {
        QString id;        // 实例 id
        QString name;      // 插件显示名
        QString stateFile; // 实例状态文件绝对路径（由管理器写、插件读）
        QRect rect;        // 全局坐标（逻辑像素）
    };

    explicit DesktopEditOverlay(QScreen *screen, QWidget *parent = nullptr);

    QScreen *targetScreen() const { return m_screen; }
    void setWidgets(const QList<WidgetInfo> &widgets);
    // 与右侧栏保持相同的材质参数（透明度 + 圆角）
    void setPanelStyle(quint8 maskAlpha, int radius);

Q_SIGNALS:
    void exitRequested();
    void widgetMoved(const QString &id, const QRect &rect);
    void removeRequested(const QString &id);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void setupLayerShell();
    void setupChrome();
    void applyPanelStyle();
    QRect localRect(const QRect &globalRect) const;
    QPointF toGlobal(const QPointF &local) const;
    int widgetIndexAt(const QPoint &globalPos) const;
    int activeWidgetIndex() const;
    void updateHover(const QPoint &globalPos);
    void updateChrome();
    void positionToolbar();
    void clampToScreen(QRect &rect) const;
    void writePlacement(const WidgetInfo &widget);

    QScreen *m_screen = nullptr;
    QList<WidgetInfo> m_widgets;
    int m_hoverIndex = -1;
    int m_dragIndex = -1;
    QPointF m_dragOffset;
    bool m_writeWarned = false;
    quint8 m_maskAlpha = 204;
    int m_panelRadius = 12;

    Dtk::Widget::DBlurEffectWidget *m_toolbar = nullptr;
    Dtk::Widget::DLabel *m_toolbarLabel = nullptr;
    Dtk::Widget::DSuggestButton *m_doneButton = nullptr;
    Dtk::Widget::DBlurEffectWidget *m_namePanel = nullptr;
    Dtk::Widget::DLabel *m_nameLabel = nullptr;
    Dtk::Widget::DWindowCloseButton *m_closeButton = nullptr;
};

#endif // DESKTOPEDITOVERLAY_H
