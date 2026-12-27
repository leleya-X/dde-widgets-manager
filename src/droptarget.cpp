// SPDX-License-Identifier: GPL-3.0-or-later
#include "droptarget.h"

#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QGuiApplication>
#include <QScreen>
#include <QCursor>

DropTarget *DropTarget::instance()
{
    static DropTarget *inst = new DropTarget;
    return inst;
}

DropTarget::DropTarget()
    : QWidget(nullptr, Qt::FramelessWindowHint | Qt::Tool)
{
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setAcceptDrops(true);
    setFocusPolicy(Qt::NoFocus);
    setMouseTracking(true);
}

void DropTarget::showForDrag()
{
    QScreen *screen = QGuiApplication::screenAt(QCursor::pos());
    if (!screen)
        screen = QGuiApplication::primaryScreen();
    if (screen)
        setGeometry(screen->geometry());
    show();
    raise();
}

void DropTarget::hideAfterDrag()
{
    hide();
}

void DropTarget::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasFormat(mimeType())) {
        event->acceptProposedAction();
        return;
    }
    event->ignore();
}

void DropTarget::dragMoveEvent(QDragMoveEvent *event)
{
    if (event->mimeData()->hasFormat(mimeType())) {
        event->acceptProposedAction();
        return;
    }
    event->ignore();
}

void DropTarget::dropEvent(QDropEvent *event)
{
    const QMimeData *mime = event->mimeData();
    if (!mime->hasFormat(mimeType())) {
        event->ignore();
        return;
    }

    const QString pluginId = QString::fromUtf8(mime->data(mimeType()));
    const QPoint pos = mapToGlobal(event->position().toPoint());
    event->acceptProposedAction();
    hide();
    Q_EMIT widgetDropped(pluginId, pos);
}
