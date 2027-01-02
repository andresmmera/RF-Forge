#include "gui/BlockSymbols.h"

#include <algorithm>
#include <cmath>

#include <QPainterPath>
#include <QPixmap>

#include "core/BlockFactory.h"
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
        case Block::Kind::InterceptMeter:
        case Block::Kind::NoiseAnalyzer: return QColor("#fdebd0");
        case Block::Kind::Splitter: return QColor("#e8daef");
        case Block::Kind::Combiner: return QColor("#e8daef");
        case Block::Kind::Coupler: return QColor("#e8f8f5");
        case Block::Kind::Diplexer: return QColor("#d4e6f1");
        case Block::Kind::Isolator: return QColor("#f6ddcc");
        case Block::Kind::Mixer: return QColor("#fdebd0");
        case Block::Kind::QuadratureMixer: return QColor("#fdebd0");
        case Block::Kind::IqCombiner: return QColor("#f2f3f4");
        case Block::Kind::Antenna: return QColor("#d5f5e3");
        case Block::Kind::PathLoss: return QColor("#eaf2f8");
        case Block::Kind::Adc: return QColor("#f2f3f4");
        case Block::Kind::Cell: return QColor("#d6dbf5");
        case Block::Kind::Nonlinear: return QColor("#fcf3cf");
        default: return Qt::white;  // circuit-level elements are line drawings
    }
    return Qt::white;
}

// ---- Circuit-level elements ----------------------------------------------------------

QPointF elementPin(const Block& e, bool isOutput, int index) {
    if (e.kind() == Block::Kind::Ground) return {0, 0};
    const int count = isOutput ? e.outputCount() : e.inputCount();
    return {isOutput ? 40.0 : -40.0, (index - (count - 1) / 2.0) * 40.0};
}

qreal elementHalfHeight(const Block& e) {
    const int rows = std::max(e.inputCount(), e.outputCount());
    if (e.kind() == Block::Kind::Ground) return 20.0;
    if (e.kind() == Block::Kind::SParameterFile) return 20.0 * rows - 2.0;
    return rows > 1 ? 28.0 : 14.0;
}

void drawElement(QPainter* p, const Block& e) {
    QPainterPath path;
    auto line = [&](qreal x1, qreal y1, qreal x2, qreal y2) {
        path.moveTo(x1, y1);
        path.lineTo(x2, y2);
    };
    auto groundAt = [&](qreal x, qreal y) {
        for (int i = 0; i < 3; ++i) line(x - 10 + 4 * i, y + 4 * i, x + 10 - 4 * i, y + 4 * i);
    };
    auto coil = [&](qreal x, qreal bulge) {  // vertical winding from y = -20 to 20
        path.moveTo(x, -20);
        for (int i = 0; i < 4; ++i) path.cubicTo(x + bulge, -20 + 10 * i, x + bulge, -10 + 10 * i, x, -10 + 10 * i);
    };
    switch (e.kind()) {
        case Block::Kind::Resistor:
            line(-40, 0, -20, 0);
            for (int i = 0; i < 6; ++i) path.lineTo(-20 + 40 * (i + 0.5) / 6.0, i % 2 ? 8 : -8);
            path.lineTo(20, 0);
            path.lineTo(40, 0);
            break;
        case Block::Kind::Inductor:
            line(-40, 0, -24, 0);
            for (int i = 0; i < 4; ++i) path.arcTo(QRectF(-24 + 12 * i, -7, 12, 14), 180, -180);
            path.lineTo(40, 0);
            break;
        case Block::Kind::Capacitor:
            line(-40, 0, -4, 0);
            line(4, 0, 40, 0);
            line(-4, -13, -4, 13);
            line(4, -13, 4, 13);
            break;
        case Block::Kind::TransmissionLine:
            line(-40, 0, -26, 0);
            line(26, 0, 40, 0);
            path.addRect(-26, -7, 52, 14);
            break;
        case Block::Kind::Stub:
            line(-40, 0, -26, 0);
            path.addRect(-26, -7, 46, 14);
            if (e.text("end") == "Short") {  // hatched end wall
                line(20, -12, 20, 12);
                for (int y = -12; y <= 8; y += 5) line(20, y + 4, 25, y);
            }
            break;
        case Block::Kind::CoupledLines:
            for (int side : {-1, 1}) {
                line(-40, 20 * side, -26, 9 * side);
                line(26, 9 * side, 40, 20 * side);
                path.addRect(-26, side < 0 ? -15 : 3, 52, 12);
            }
            break;
        case Block::Kind::Transformer:
            line(-40, -20, -12, -20);
            line(-40, 20, -12, 20);
            line(12, -20, 40, -20);
            line(12, 20, 40, 20);
            coil(-12, 9);
            coil(12, -9);
            path.addEllipse(QPointF(-18, -13), 1.5, 1.5);
            path.addEllipse(QPointF(18, -13), 1.5, 1.5);
            break;
        case Block::Kind::Vccs:
            line(-40, -20, -22, -20);
            line(-40, 20, -22, 20);
            path.addEllipse(QPointF(-20, -20), 2, 2);
            path.addEllipse(QPointF(-20, 20), 2, 2);
            line(-23, -11, -17, -11);  // + and - of the control voltage
            line(-20, -14, -20, -8);
            line(-23, 11, -17, 11);
            line(40, -20, 14, -20);
            path.lineTo(14, -14);
            line(14, 14, 14, 20);
            path.lineTo(40, 20);
            line(14, -14, 28, 0);
            path.lineTo(14, 14);
            path.lineTo(0, 0);
            path.lineTo(14, -14);
            line(14, -7, 14, 7);
            line(10, 3, 14, 7);
            path.lineTo(18, 3);
            break;
        case Block::Kind::SParameterFile: {
            const qreal h = elementHalfHeight(e);
            path.addRect(-26, -h, 52, 2 * h);
            for (int i = 0; i < e.inputCount(); ++i) line(-40, elementPin(e, false, i).y(), -26, elementPin(e, false, i).y());
            for (int i = 0; i < e.outputCount(); ++i) line(26, elementPin(e, true, i).y(), 40, elementPin(e, true, i).y());
            break;
        }
        case Block::Kind::Ground:
            line(0, 0, 0, 10);
            groundAt(0, 10);
            break;
        case Block::Kind::Port:
            line(40, 0, 26, 0);
            path.lineTo(16, -11);
            path.lineTo(-12, -11);
            path.lineTo(-12, 11);
            path.lineTo(16, 11);
            path.lineTo(26, 0);
            break;
        default: break;
    }
    p->setBrush(Qt::NoBrush);
    p->drawPath(path);
}

void drawSymbol(QPainter* p, Block::Kind kind, const QRectF& r) {
    for (const auto& entry : BlockFactory::catalog()) {
        if (entry.level != CellLevel::Circuit || entry.kind != kind || kind == Block::Kind::Analyzer || kind == Block::Kind::Nonlinear) continue;
        const auto element = BlockFactory::create(entry.typeName, 1);
        const qreal scale = std::min(r.width() / 80.0, r.height() / (2.0 * elementHalfHeight(*element)));
        p->save();
        p->translate(r.center() - QPointF(0, kind == Block::Kind::Ground ? r.height() / 2 : 0));
        p->scale(scale, scale);
        QPen pen = p->pen();
        pen.setCosmetic(true);
        p->setPen(pen);
        drawElement(p, *element);
        p->restore();
        return;
    }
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
        case Block::Kind::NoiseAnalyzer: {  // screen with a noise trace
            path.addRect(r);
            static const double levels[] = {0.1, -0.5, 0.35, -0.15, 0.6, -0.6, 0.2, -0.3, 0.5, -0.1};
            constexpr int count = 10;
            for (int i = 0; i < count; ++i) {
                const QPointF point(r.left() + 3 + (r.width() - 6) * i / (count - 1), c.y() - levels[i] * h / 2.0);
                if (i == 0) path.moveTo(point);
                else path.lineTo(point);
            }
            break;
        }
        case Block::Kind::InterceptMeter:  // two tones and their products
            path.moveTo(r.bottomLeft());
            path.lineTo(r.bottomRight());
            for (const auto& [x, height] : {std::pair{0.14, 0.35}, std::pair{0.38, 1.0}, std::pair{0.62, 1.0}, std::pair{0.86, 0.35}}) {
                path.moveTo(r.left() + r.width() * x, r.bottom());
                path.lineTo(r.left() + r.width() * x, r.bottom() - h * height);
            }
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
        case Block::Kind::QuadratureMixer: {  // one line in, two mixers, two lines out
            const qreal rad = h * 0.21, x = c.x() + h * 0.1;
            path.moveTo(r.left(), c.y());
            path.lineTo(x - h * 0.45, c.y());
            for (qreal y : {r.top() + rad, r.bottom() - rad}) {
                path.moveTo(x - h * 0.45, c.y());
                path.lineTo(x - h * 0.45, y);
                path.lineTo(x - rad, y);
                path.addEllipse(QPointF(x, y), rad, rad);
                path.moveTo(x - rad * 0.7, y - rad * 0.7);
                path.lineTo(x + rad * 0.7, y + rad * 0.7);
                path.moveTo(x - rad * 0.7, y + rad * 0.7);
                path.lineTo(x + rad * 0.7, y - rad * 0.7);
                path.moveTo(x + rad, y);
                path.lineTo(r.right(), y);
            }
            break;
        }
        case Block::Kind::IqCombiner:  // a vector in the complex plane
            path.moveTo(c.x() - h * 0.5, r.bottom() - h * 0.2);
            path.lineTo(c.x() + h * 0.6, r.bottom() - h * 0.2);
            path.moveTo(c.x() - h * 0.3, r.bottom());
            path.lineTo(c.x() - h * 0.3, r.top());
            path.moveTo(c.x() - h * 0.3, r.bottom() - h * 0.2);
            path.lineTo(c.x() + h * 0.35, r.top() + h * 0.15);
            path.addEllipse(QPointF(c.x() + h * 0.35, r.top() + h * 0.15), 2, 2);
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
        case Block::Kind::Cell:  // a schematic inside a block
            path.addRect(r);
            path.moveTo(r.left(), c.y());
            path.lineTo(r.left() + r.width() * 0.3, c.y());
            path.addRect(QRectF(r.left() + r.width() * 0.3, r.top() + h * 0.25, r.width() * 0.4, h * 0.5));
            path.moveTo(r.left() + r.width() * 0.7, c.y());
            path.lineTo(r.right(), c.y());
            break;
        case Block::Kind::Nonlinear:  // compression curve on its axes
            path.moveTo(r.topLeft());
            path.lineTo(r.bottomLeft());
            path.lineTo(r.bottomRight());
            path.moveTo(r.bottomLeft());
            path.cubicTo(r.left() + r.width() * 0.45, r.top() + h * 0.1, r.left() + r.width() * 0.6, r.top() + h * 0.15, r.right(), r.top() + h * 0.12);
            break;
        case Block::Kind::Source:  // sine wave
            path.moveTo(r.left(), c.y());
            for (int i = 1; i <= 24; ++i) {
                const qreal t = i / 24.0;
                path.lineTo(r.left() + t * r.width(), c.y() - std::sin(t * 4.0 * kPi) * h / 2.0);
            }
            break;
        default: break;  // circuit-level elements are drawn above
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
    const bool plain = fillColor(kind) == QColor(Qt::white);  // component symbols are wide and flat: use more of the tile
    const qreal mx = plain ? 0.1 : 0.2;
    drawSymbol(&p, kind, tile.adjusted(size.width() * mx, size.height() * 0.22, -size.width() * mx, -size.height() * 0.22));
    return QIcon(pixmap);
}

}  // namespace rf::BlockSymbols
