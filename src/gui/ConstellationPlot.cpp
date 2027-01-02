#include "gui/ConstellationPlot.h"

#include <algorithm>
#include <cmath>
#include <set>

#include "gui/Style.h"

namespace rf {

ConstellationPlot::ConstellationPlot(QWidget* parent) : PlotCanvas(parent) { setMinimumSize(200, 200); }

void ConstellationPlot::setClouds(const QVector<Cloud>& clouds) {
    clouds_ = clouds;
    update();
}

void ConstellationPlot::paintPlot(QPainter& p) {
    const QSize size = canvasSize();
    p.fillRect(QRect(QPoint(0, 0), size), canvasColor(QPalette::Base));
    p.setRenderHint(QPainter::Antialiasing);
    p.setFont(pixelFont(11));
    const QColor text = canvasColor(QPalette::Text);
    if (clouds_.isEmpty()) {
        p.setPen(canvasColor(QPalette::PlaceholderText));
        p.drawText(QRect(QPoint(0, 0), size), Qt::AlignCenter,
                   tr("No constellation to draw.\n\nIn the properties of a Scope, choose the waveform of the source\n"
                      "in \"Channel / ACLR\" and switch \"EVM\" on. Then press Run (F5)."));
        return;
    }

    const double side = std::min(size.width(), size.height()) - 20.0;
    const QRectF area((size.width() - side) / 2.0, (size.height() - side) / 2.0, side, side);
    constexpr double kExtent = 1.6;  // the corners of 256-QAM are at 1.15; the rest is room for errors
    auto toPixel = [&](const Sample& z) { return area.center() + QPointF(z.real(), -z.imag()) * (side / 2.0 / kExtent); };
    QColor grid = text;
    grid.setAlpha(60);
    p.setPen(grid);
    p.drawLine(QPointF(area.left(), area.center().y()), QPointF(area.right(), area.center().y()));
    p.drawLine(QPointF(area.center().x(), area.top()), QPointF(area.center().x(), area.bottom()));
    p.setPen(text);
    p.drawRect(area);
    p.drawText(area.adjusted(4, 2, -4, -2), Qt::AlignRight | Qt::AlignVCenter, "I");
    p.drawText(area.adjusted(4, 2, -4, -2), Qt::AlignHCenter | Qt::AlignTop, "  Q");

    p.save();
    p.setClipRect(area);
    QVector<const Cloud*> order;
    for (const Cloud& c : clouds_) order.append(&c);
    std::stable_sort(order.begin(), order.end(), [](const Cloud* a, const Cloud* b) { return a->evm > b->evm; });
    for (const Cloud* cloud : order) {
        const Cloud& c = *cloud;
        p.setPen(Qt::NoPen);
        p.setBrush(c.color);
        for (const Sample& z : c.points) p.drawEllipse(toPixel(z), 1.3, 1.3);
    }
    std::set<int> qamOrders;
    for (const Cloud& c : clouds_) qamOrders.insert(c.qamOrder);
    p.setPen(QPen(text, 1.2));
    for (int qam : qamOrders) {  // crosses at the ideal points
        const int levels = static_cast<int>(std::lround(std::sqrt(qam)));
        const double norm = 1.0 / std::sqrt(2.0 * (qam - 1) / 3.0);
        const double r = std::min(4.0, norm * side / 2.0 / kExtent * 0.6);
        for (int i = 0; i < levels; ++i) {
            for (int q = 0; q < levels; ++q) {
                const QPointF c = toPixel(Sample(2 * i - (levels - 1), 2 * q - (levels - 1)) * norm);
                p.drawLine(c - QPointF(r, 0), c + QPointF(r, 0));
                p.drawLine(c - QPointF(0, r), c + QPointF(0, r));
            }
        }
    }
    p.restore();

    const QFontMetrics fm(p.font());
    double y = area.top() + 6;
    for (const Cloud& c : clouds_) {
        const QRectF box(area.left() + 6, y, fm.horizontalAdvance(c.label) + 20, fm.height() + 2);
        QColor background = canvasColor(QPalette::Base);
        background.setAlpha(210);
        p.fillRect(box, background);
        p.setPen(Qt::NoPen);
        p.setBrush(c.color);
        p.drawEllipse(QPointF(box.left() + 7, box.center().y()), 4, 4);
        p.setPen(text);
        p.drawText(box.adjusted(16, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, c.label);
        y += box.height() + 2;
    }
}

}  // namespace rf
