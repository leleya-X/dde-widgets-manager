// SPDX-License-Identifier: GPL-3.0-or-later
// 对照 dde-file-manager 桌面画布（CanvasView）的 drop 处理：拖动卡片时显示一个
// 全屏透明接收窗口，接收自定义 MIME 并在落点处生成桌面小组件。
#ifndef DROPTARGET_H
#define DROPTARGET_H

#include <QWidget>
#include <QPoint>

class DropTarget : public QWidget
{
    Q_OBJECT
public:
    static DropTarget *instance();
    static QString mimeType() { return QStringLiteral("application/x-dde-desktop-widget"); }

    void showForDrag();
    void hideAfterDrag();

Q_SIGNALS:
    void widgetDropped(const QString &pluginId, const QPoint &globalPos);

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    explicit DropTarget();
};

#endif // DROPTARGET_H
