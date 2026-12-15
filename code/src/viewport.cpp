#include "viewport.hpp"

#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>

Viewport::Viewport(QWidget *parent) : QWidget(parent)
{
    setMinimumSize(320, 220);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAccessibleName(tr("Вид сцены из камеры"));
}

void Viewport::setImage(const QImage &image)
{
    image_ = image;
    update();
}

QRectF Viewport::imageRect() const
{
    QSizeF size = image_.isNull() ? QSizeF(16, 9) : QSizeF(image_.size());
    size.scale(QSizeF(width(), height()), Qt::KeepAspectRatio);
    return QRectF(QPointF((width() - size.width()) / 2.0, (height() - size.height()) / 2.0), size);
}

void Viewport::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    const QRectF target = imageRect();
    painter.fillRect(rect(), QColor("#10151d"));
    if (image_.isNull()) {
        painter.setPen(palette().color(QPalette::WindowText));
        painter.drawText(target, Qt::AlignCenter, tr("Построение первого кадра…"));
    } else {
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.drawImage(target, image_);
    }
}

void Viewport::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || !imageRect().contains(event->position()))
        return;
    pressed_ = true;
    dragged_ = false;
    anchor_ = event->position();
    emit orbitStarted();
}

void Viewport::mouseMoveEvent(QMouseEvent *event)
{
    if (!pressed_ || !(event->buttons() & Qt::LeftButton))
        return;
    const QPointF delta = event->position() - anchor_;
    if (!dragged_ && delta.manhattanLength() < QApplication::startDragDistance())
        return;
    dragged_ = true;
    setCursor(Qt::ClosedHandCursor);
    emit orbited(delta);
}

void Viewport::mouseReleaseEvent(QMouseEvent *event)
{
    if (!pressed_ || event->button() != Qt::LeftButton)
        return;
    pressed_ = false;
    unsetCursor();
    const QRectF target = imageRect();
    if (!dragged_ && target.contains(event->position())) {
        const QPointF local = event->position() - target.topLeft();
        emit picked(QPointF(local.x() / target.width(), local.y() / target.height()));
    }
}

void Viewport::wheelEvent(QWheelEvent *event)
{
    if (imageRect().contains(event->position()) && event->angleDelta().y()) {
        emit zoomed(event->angleDelta().y() / 120.0);
        event->accept();
    } else {
        event->ignore();
    }
}
