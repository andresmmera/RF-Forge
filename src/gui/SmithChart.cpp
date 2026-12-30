#include "gui/SmithChart.h"

#include "core/Units.h"
#include "gui/Style.h"

#include <cmath>

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

namespace rf {

SmithChart::SmithChart(QWidget* parent) : PlotCanvas(parent) {
    setMinimumSize(240, 240);
    setMouseTracking(true);
}

void SmithChart::setCurves(const QVector<Curve>& curves) {
    curves_ = curves;
    update();
}

QRectF SmithChart::chartRect() const {
    const QSize c = canvasSize();
    const double side = std::min(c.width(), c.height()) - 24.0;
    return QRectF((c.width() - side) / 2.0, (c.height() - side) / 2.0, side, side);
}

QPointF SmithChart::toPixel(Complex g) const {
    const QRectF r = chartRect();
    return QPointF(r.center().x() + g.real() * r.width() / 2.0, r.center().y() - g.imag() * r.height() / 2.0);
}

void SmithChart::paintPlot(QPainter& p) {
    p.setRenderHint(QPainter::Antialiasing);
    p.setFont(pixelFont(11));
    p.fillRect(QRect(QPoint(0, 0), canvasSize()), canvasColor(QPalette::Base));
    const QRectF r = chartRect();
    const QColor text = canvasColor(QPalette::Text);
    QColor grid = text;
    grid.setAlpha(60);

    // Grid: constant-resistance circles and constant-reactance arcs, clipped to the unit circle.
    p.setPen(text);
    p.drawEllipse(r);
    QPainterPath unitCircle;
    unitCircle.addEllipse(r);
    p.save();
    p.setClipPath(unitCircle);
    p.setPen(grid);
    p.drawLine(QPointF(r.left(), r.center().y()), QPointF(r.right(), r.center().y()));
    const double half = r.width() / 2.0;
    for (double rr : {0.2, 0.5, 1.0, 2.0, 5.0}) {  // circle centre (rr/(1+rr), 0), radius 1/(1+rr)
        const double radius = half / (1.0 + rr);
        p.drawEllipse(QPointF(r.center().x() + half * rr / (1.0 + rr), r.center().y()), radius, radius);
    }
    for (double x : {0.2, 0.5, 1.0, 2.0, 5.0, -0.2, -0.5, -1.0, -2.0, -5.0}) {  // centre (1, 1/x), radius 1/|x|
        const double radius = half / std::abs(x);
        p.drawEllipse(QPointF(r.center().x() + half, r.center().y() - half / x), radius, radius);
    }
    p.restore();

    // Curves: circle = first point (start frequency), square = last point.
    for (const Curve& c : curves_) {
        if (c.gamma.empty()) continue;
        QPainterPath path(toPixel(c.gamma.front()));
        for (const Complex& g : c.gamma) path.lineTo(toPixel(g));
        p.setPen(QPen(c.color, 1.8));
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);
        p.setBrush(c.color);
        p.drawEllipse(toPixel(c.gamma.front()), 4, 4);
        p.drawRect(QRectF(toPixel(c.gamma.back()) - QPointF(3.5, 3.5), QSizeF(7, 7)));
    }

    // Legend.
    const QFontMetrics fm(pixelFont(11));
    int y = 6;
    for (const Curve& c : curves_) {
        p.setPen(QPen(c.color, 3));
        p.drawLine(8, y + 7, 24, y + 7);
        p.setPen(text);
        p.drawText(30, y + fm.ascent(), c.label);
        y += fm.height() + 2;
    }
    if (!curves_.isEmpty()) {
        p.setPen(text);
        p.drawText(8, canvasSize().height() - 8, tr("● start frequency   ■ stop frequency"));
    }

    // Hover read-out: nearest curve point within 14 px.
    if (cursor_.x() < 0 || onSheet()) return;
    double best = 14.0 * 14.0;
    const Curve* bestCurve = nullptr;
    std::size_t bestIndex = 0;
    for (const Curve& c : curves_) {
        for (std::size_t i = 0; i < c.gamma.size(); ++i) {
            const QPointF d = toPixel(c.gamma[i]) - QPointF(cursor_);
            const double dist = d.x() * d.x() + d.y() * d.y();
            if (dist < best) { best = dist; bestCurve = &c; bestIndex = i; }
        }
    }
    if (!bestCurve) return;
    const Complex g = bestCurve->gamma[bestIndex];
    const Complex z = 50.0 * (1.0 + g) / (1.0 - g);  // impedance in ohms
    const QString info = tr("%1  %2 MHz\n|Γ| = %3   ∠ %4°\nZ = %5 %6 j%7 Ω")
                             .arg(bestCurve->label)
                             .arg(bestCurve->freqHz[bestIndex] / 1e6, 0, 'f', 3)
                             .arg(std::abs(g), 0, 'f', 3)
                             .arg(std::arg(g) * 180.0 / kPi, 0, 'f', 1)
                             .arg(z.real(), 0, 'f', 1)
                             .arg(z.imag() < 0 ? "-" : "+")
                             .arg(std::abs(z.imag()), 0, 'f', 1);
    const QPointF pt = toPixel(g);
    p.setPen(QPen(text, 2));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(pt, 7, 7);
    const QRectF box(width() - 190, height() - 64, 184, 58);
    p.fillRect(box, canvasColor(QPalette::Window));
    p.setPen(text);
    p.drawRect(box);
    p.drawText(box.adjusted(6, 4, -4, -4), Qt::AlignLeft | Qt::AlignVCenter, info);
}

void SmithChart::mouseMoveEvent(QMouseEvent* event) {
    cursor_ = event->position().toPoint();
    update();
}

void SmithChart::leaveEvent(QEvent*) {
    cursor_ = QPoint(-1, -1);
    update();
}

}  // namespace rf
