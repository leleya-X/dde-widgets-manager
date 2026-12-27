// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef DESKTOPEDITOVERLAY_H
#define DESKTOPEDITOVERLAY_H

#include <DLabel>
#include <DIconButton>

#include <QList>
#include <QPointF>
#include <QRect>
#include <QWidget>

class QScreen;
class DesktopEditConfigPanel;

/*!
 * \brief 桌面编辑模式的输入层（对应 KDE Plasma 桌面编辑模式里的 containment）。
 *
 * 小组件（dde-shell 插件）是独立进程的 layer-shell 窗口，自己保持点击穿透；
 * 进入编辑模式后由本窗口以 LayerButtom 层盖住桌面，统一接收拖动，并把新位置
 * 写回该实例的状态文件，由插件应用。这样组件本身不承担任何编辑/拖动逻辑。
 *
 * 编辑层的界面元素全部使用 DTK 原生控件：顶部“完成”工具条是独立的
 * DesktopEditToolbar 顶层 DBlurEffectWidget 窗口；本窗口提供全屏输入层、
 * 每个实例的 DLabel 名标签、默认 DIconButton 移除按钮，以及底部的
 * “配置<组件名>”入口（底部不够时放到顶部）。配置入口的框体是独立的顶层
 * DesktopEditConfigPanel 小窗口，和“完成”工具条一样只模糊自身范围；按钮仍
 * 是原来的 DTK DCommandLinkButton。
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
    ~DesktopEditOverlay() override;

    QScreen *targetScreen() const { return m_screen; }
    void setWidgets(const QList<WidgetInfo> &widgets);
    void setPanelStyle(quint8 maskAlpha, int radius);

Q_SIGNALS:
    void exitRequested();
    void widgetMoved(const QString &id, const QRect &rect);
    void removeRequested(const QString &id);
    void configureRequested(const QString &id);

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void setupLayerShell();
    void rebuildChrome();
    QRect localRect(const QRect &globalRect) const;
    QPointF toGlobal(const QPointF &local) const;
    int widgetIndexAt(const QPoint &globalPos) const;
    void updateHover(const QPoint &globalPos);
    void updateChrome();
    void setConfigPanelsSuppressed(bool suppressed);
    void clampToScreen(QRect &rect) const;
    void writePlacement(const WidgetInfo &widget);

    QScreen *m_screen = nullptr;
    QList<WidgetInfo> m_widgets;
    int m_hoverIndex = -1;
    int m_dragIndex = -1;
    QPointF m_dragOffset;
    bool m_writeWarned = false;
    bool m_configPanelsSuppressed = false;

    QList<Dtk::Widget::DLabel *> m_nameLabels;
    QList<Dtk::Widget::DIconButton *> m_closeButtons;
    QList<DesktopEditConfigPanel *> m_configPanels;
    quint8 m_panelMaskAlpha = 204;
    int m_panelRadius = 0;
};

#endif // DESKTOPEDITOVERLAY_H
