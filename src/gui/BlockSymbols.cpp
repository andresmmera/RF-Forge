#include "gui/BlockSymbols.h"

#include <cmath>

#include <QPainterPath>
#include <QPixmap>

#include "core/Units.h"

namespace rf::BlockSymbols {

QColor fillColor(Block::Kind kind) {
    switch (kind) {
        case Block::Kind::Source: return QColor("#d5f5e3");
        case Block::Kind::Amplifier: return QColor("#fcf3cf");
        case Block::Kind::Attenuator: return QColor("#ebdef0");
        case Block::Kind::Filter: return QColor("#d6eaf8");
        case Block::Kind::Scope: return QColor("#fadbd8");
        case Block::Kind::Line: return QColor("#e5e8e8");
        case Block::Kind::Tilt: return QColor("#d1f2eb");
        case Block::Kind::Analyzer: return QColor("#fdebd0");
        case Block::Kind::Splitter: return QColor("#e8daef");
        case Block::Kind::Combiner: return QColor("#e8daef");
        case Block::Kind::Coupler: return QColor("#e8f8f5");
        case Block::Kind::Diplexer: return QColor("#d4e6f1");
        case Block::Kind::Isolator: return QColor("#f6ddcc");
        case Block::Kind::Mixer: return QColor("#fdebd0");
        case Block::Kind::Antenna: return QColor("#d5f5e3");
        case Block::Kind::PathLoss: return QColor("#eaf2f8");
        case Block::Kind::Adc: return QColor("#f2f3f4");
    }
    return Qt::white;
}

void drawSymbol(QPainter* p, Block::Kind kind, const QRectF& r) {
    QPainterPath path;
    const QPointF c = r.center();
    const qreal h = r.height();
    switch (kind) {
        case Block::Kind::Amplifier:  // triangle
            path.moveTo(r.topLeft());
            path.lineTo(r.right(), c.y());
            path.lineTo(r.bottomLeft());
            path.closeSubpath();
            break;
        case Block::Kind::Attenuator:  // resistor zig-zag
            path.moveTo(r.left(), c.y());
            for (int i = 0; i < 6; ++i) {
                path.lineTo(r.left() + r.width() * (i + 0.5) / 6.0, (i % 2 == 0) ? r.top() : r.bottom());
            }
            path.lineTo(r.right(), c.y());
            break;
        case Block::Kind::Filter:  // band-pass bell
            path.moveTo(r.left(), r.bottom());
            path.cubicTo(c.x() - r.width() * 0.2, r.bottom(), c.x() - r.width() * 0.2, r.top(), c.x(), r.top());
            path.cubicTo(c.x() + r.width() * 0.2, r.top(), c.x() + r.width() * 0.2, r.bottom(), r.right(), r.bottom());
            break;
        case Block::Kind::Scope: {  // analyser screen with a spectrum trace
            path.addRect(r);
            const qreal base = r.bottom() - 3;
            path.moveTo(r.left() + 2, base);
            path.lineTo(r.left() + r.width() * 0.30, base);
            path.lineTo(r.left() + r.width() * 0.40, r.top() + 4);
            path.lineTo(r.left() + r.width() * 0.50, base);
            path.lineTo(r.left() + r.width() * 0.65, r.top() + 8);
            path.lineTo(r.left() + r.width() * 0.75, base);
            path.lineTo(r.right() - 2, base);
            break;
        }
        case Block::Kind::Line:  // two conductors
            path.moveTo(r.left(), r.top() + 3);
            path.lineTo(r.right(), r.top() + 3);
            path.moveTo(r.left(), r.bottom() - 3);
            path.lineTo(r.right(), r.bottom() - 3);
            path.moveTo(r.left() + 4, r.top() + 3);
            path.lineTo(r.left() + 4, r.bottom() - 3);
            break;
        case Block::Kind::Tilt:  // rising slope
            path.moveTo(r.left(), r.bottom() - 2);
            path.cubicTo(r.left() + r.width() * 0.4, r.bottom() - 2, r.left() + r.width() * 0.6, r.top() + 2, r.right(), r.top() + 2);
            break;
        case Block::Kind::Analyzer:  // Smith-chart circle with its axis
            path.addEllipse(c, h / 2.0, h / 2.0);
            path.moveTo(c.x() - h / 2.0, c.y());
            path.lineTo(c.x() + h / 2.0, c.y());
            path.addEllipse(QPointF(c.x() + h / 4.0, c.y()), h / 4.0, h / 4.0);
            break;
        case Block::Kind::Splitter:  // one line in, two out
            path.moveTo(r.left(), c.y());
            path.lineTo(c.x(), c.y());
            path.lineTo(r.right(), r.top() + 2);
            path.moveTo(c.x(), c.y());
            path.lineTo(r.right(), r.bottom() - 2);
            break;
        case Block::Kind::Combiner:  // two lines in, one out
            path.moveTo(r.left(), r.top() + 2);
            path.lineTo(c.x(), c.y());
            path.lineTo(r.left(), r.bottom() - 2);
            path.moveTo(c.x(), c.y());
            path.lineTo(r.right(), c.y());
            break;
        case Block::Kind::Coupler:  // two lines with coupling ticks
            path.moveTo(r.left(), r.top() + 3);
            path.lineTo(r.right(), r.top() + 3);
            path.moveTo(r.left(), r.bottom() - 3);
            path.lineTo(r.right(), r.bottom() - 3);
            for (qreal x : {c.x() - 4, c.x(), c.x() + 4}) {
                path.moveTo(x, r.top() + 3);
                path.lineTo(x, r.bottom() - 3);
            }
            break;
        case Block::Kind::Diplexer:  // junction with two filtered legs
            path.moveTo(r.left(), c.y());
            path.lineTo(c.x() - 2, c.y());
            path.addEllipse(QPointF(c.x(), c.y()), 2, 2);
            path.moveTo(c.x() + 2, c.y());
            path.lineTo(r.right() - 6, r.top() + 3);
            path.moveTo(c.x() + 2, c.y());
            path.lineTo(r.right() - 6, r.bottom() - 3);
            path.moveTo(r.right() - 6, r.top() + 3);
            path.lineTo(r.right(), r.top() + 3);
            path.moveTo(r.right() - 6, r.bottom() - 3);
            path.lineTo(r.right(), r.bottom() - 3);
            break;
        case Block::Kind::Isolator:  // circle with a one-way arrow
            path.addEllipse(c, h / 2.0, h / 2.0);
            path.moveTo(c.x() - h / 4.0, c.y());
            path.lineTo(c.x() + h / 4.0, c.y());
            path.moveTo(c.x() + h / 4.0 - 4, c.y() - 3);
            path.lineTo(c.x() + h / 4.0, c.y());
            path.lineTo(c.x() + h / 4.0 - 4, c.y() + 3);
            break;
        case Block::Kind::Mixer:  // circle with a cross
            path.addEllipse(c, h / 2.0, h / 2.0);
            path.moveTo(c.x() - h * 0.35, c.y() - h * 0.35);
            path.lineTo(c.x() + h * 0.35, c.y() + h * 0.35);
            path.moveTo(c.x() - h * 0.35, c.y() + h * 0.35);
            path.lineTo(c.x() + h * 0.35, c.y() - h * 0.35);
            break;
        case Block::Kind::Antenna:  // pole with a Y on top
            path.moveTo(c.x(), r.bottom());
            path.lineTo(c.x(), c.y() - h * 0.05);
            path.moveTo(c.x() - h * 0.38, r.top());
            path.lineTo(c.x(), c.y() - h * 0.05);
            path.lineTo(c.x() + h * 0.38, r.top());
            break;
        case Block::Kind::PathLoss:  // radiating arcs
            for (double k : {0.35, 0.65, 0.95}) {
                const qreal rad = h * k;
                path.arcMoveTo(QRectF(r.left() + 2 - rad, c.y() - rad, 2 * rad, 2 * rad), 35);
                path.arcTo(QRectF(r.left() + 2 - rad, c.y() - rad, 2 * rad, 2 * rad), 35, -70);
            }
            path.addEllipse(QPointF(r.left() + 2, c.y()), 1.5, 1.5);
            break;
        case Block::Kind::Adc:  // staircase
            path.moveTo(r.left(), r.bottom());
            path.lineTo(r.left() + r.width() * 0.25, r.bottom());
            path.lineTo(r.left() + r.width() * 0.25, r.bottom() - h * 0.33);
            path.lineTo(r.left() + r.width() * 0.5, r.bottom() - h * 0.33);
            path.lineTo(r.left() + r.width() * 0.5, r.bottom() - h * 0.66);
            path.lineTo(r.left() + r.width() * 0.75, r.bottom() - h * 0.66);
            path.lineTo(r.left() + r.width() * 0.75, r.top());
            path.lineTo(r.right(), r.top());
            break;
        case Block::Kind::Source:  // sine wave
            path.moveTo(r.left(), c.y());
            for (int i = 1; i <= 24; ++i) {
                const qreal t = i / 24.0;
                path.lineTo(r.left() + t * r.width(), c.y() - std::sin(t * 4.0 * kPi) * h / 2.0);
            }
            break;
    }
    p->setBrush(Qt::NoBrush);
    p->drawPath(path);
}

QIcon icon(Block::Kind kind, const QSize& size) {
    const qreal ratio = 2.0;  // crisp on high-resolution screens
    QPixmap pixmap(size * ratio);
    pixmap.setDevicePixelRatio(ratio);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF tile(1, 1, size.width() - 2, size.height() - 2);
    p.setPen(QPen(QColor("#34495e"), 1.2));
    p.setBrush(fillColor(kind));
    p.drawRoundedRect(tile, 5, 5);
    p.setPen(QPen(QColor("#2c3e50"), 1.6));
    drawSymbol(&p, kind, tile.adjusted(size.width() * 0.2, size.height() * 0.22, -size.width() * 0.2, -size.height() * 0.22));
    return QIcon(pixmap);
}

}  // namespace rf::BlockSymbols
