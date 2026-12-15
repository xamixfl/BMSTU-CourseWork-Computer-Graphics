#pragma once

#include <QImage>
#include <QPointF>
#include <QWidget>

class Viewport : public QWidget {
    Q_OBJECT

public:
    explicit Viewport(QWidget *parent = nullptr);
    void setImage(const QImage &image);

signals:
    void picked(QPointF relative);
    void orbitStarted();
    void orbited(QPointF delta);
    void zoomed(double steps);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    QRectF imageRect() const;

    QImage image_;
    QPointF anchor_;
    bool pressed_{false};
    bool dragged_{false};
};
