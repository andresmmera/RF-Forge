#include "gui/SpectrumPlot.h"

#include <algorithm>
#include <cmath>

#include <QMouseEvent>
#include <QPainter>
#include <QPolygonF>
#include <QWheelEvent>

#include "gui/Style.h"

namespace rf {
namespace {

constexpr int kGrabPixels = 8;  ///< How close a click must be to grab a marker.
constexpr double kMinZoom = 1e-4;   ///< Narrowest view, as a fraction of the full span.

/// Rounds a raw tick step to 1, 2 or 5 times a power of ten.
double niceStep(double range, int targetTicks) {
    const double raw = range / targetTicks;
    const double magnitude = std::pow(10.0, std::floor(std::log10(raw)));
    const double n = raw / magnitude;
    return (n < 1.5 ? 1.0 : n < 3.5 ? 2.0 : n < 7.5 ? 5.0 : 10.0) * magnitude;
}

/// Decimals (in MHz) needed to label ticks that are `stepHz` apart.
int decimalsForStep(double stepHz) {
    if (stepHz >= 1e6) return 0;
    return std::min(6, static_cast<int>(std::ceil(-std::log10(stepHz / 1e6))));
}

}  // namespace

SpectrumPlot::SpectrumPlot(QWidget* parent) : PlotCanvas(parent) {
    setMinimumHeight(240);
    setMouseTracking(true);
}

// ---- Traces -----------------------------------------------------------------

void SpectrumPlot::setTraces(const QVector<Trace>& traces) {
    traces_ = traces;
    updateRanges();
    update();
    emit markersChanged();  // readings may have changed
}

void SpectrumPlot::setYScale(const YScale& scale) {
    yScale_ = scale;
    updateRanges();
    update();
}

void SpectrumPlot::setFrequencyRange(double lo, double hi) {
    if (!(hi > lo)) return;
    if (!traces_.isEmpty()) {
        if (hi <= dataMin_ || lo >= dataMax_ || hi - lo < (dataMax_ - dataMin_) * kMinZoom) return;
    }
    viewMin_ = lo;
    viewMax_ = hi;
    zoomed_ = true;
    update();
    emit scaleChanged();
}

void SpectrumPlot::showFullSpan() {
    resetZoom();
    update();
    emit scaleChanged();
}

void SpectrumPlot::setYAxis(const QString& unit, const QString& note, bool fitToData) {
    yUnit_ = unit;
    axisNote_ = note;
    fitY_ = fitToData;
    updateRanges();
    update();
    emit markersChanged();  // unit labels in the marker panel
}

void SpectrumPlot::setXAxis(const QString& title, const QString& unit) {
    xTitle_ = title;
    xUnit_ = unit;
    update();
}

void SpectrumPlot::updateRanges() {
    bool first = true;
    double peak = -1e300, low = 1e300;
    for (const Trace& t : traces_) {
        if (t.spectrum.freqHz.empty()) continue;
        const double lo = t.spectrum.freqHz.front(), hi = t.spectrum.freqHz.back();
        dataMin_ = first ? lo : std::min(dataMin_, lo);
        dataMax_ = first ? hi : std::max(dataMax_, hi);
        peak = std::max(peak, *std::max_element(t.spectrum.powerDbm.begin(), t.spectrum.powerDbm.end()));
        low = std::min(low, *std::min_element(t.spectrum.powerDbm.begin(), t.spectrum.powerDbm.end()));
        first = false;
    }
    if (first) {  // no data: only a fixed scale is known
        if (!yScale_.automatic) yMax_ = yScale_.top;
        if (!yScale_.automatic || !fitY_) yMin_ = yMax_ - yScale_.range;
        emit scaleChanged();
        return;
    }
    if (!yScale_.automatic) {
        yMax_ = yScale_.top;
        yMin_ = yMax_ - yScale_.range;
    } else if (fitY_) {  // span the data with a little head-room, on round numbers
        const double span = std::max(peak - low, 1.0);
        const double pad = 0.1 * span;
        const double step = niceStep(span + 2 * pad, 8);
        yMin_ = std::floor((low - pad) / step) * step;
        yMax_ = std::ceil((peak + pad) / step) * step;
    } else {
        yMax_ = std::ceil((peak + 3.0) / 10.0) * 10.0;
        yMin_ = yMax_ - yScale_.range;
    }
    // Keep the user's zoom across re-runs unless it no longer overlaps the data.
    if (!zoomed_ || viewMax_ <= dataMin_ || viewMin_ >= dataMax_) resetZoom();
    emit scaleChanged();
}

void SpectrumPlot::resetZoom() {
    viewMin_ = dataMin_;
    viewMax_ = dataMax_;
    zoomed_ = false;
}

// ---- Markers ----------------------------------------------------------------

const SpectrumPlot::Trace* SpectrumPlot::traceById(int id) const {
    for (const Trace& t : traces_) {
        if (t.id == id) return &t;
    }
    return traces_.isEmpty() ? nullptr : &traces_.first();
}

const SpectrumPlot::Trace* SpectrumPlot::traceForMarker(int i) const {
    return (i >= 0 && i < markers_.size()) ? traceById(markers_[i].traceId) : nullptr;
}

SpectrumPlot::Reading SpectrumPlot::reading(int i) const {
    Reading r;
    const Trace* t = traceForMarker(i);
    if (!t || t->spectrum.freqHz.empty()) return r;
    const std::size_t bin = nearestBin(t->spectrum, markers_[i].freqHz);
    r.valid = true;
    r.freqHz = t->spectrum.freqHz[bin];
    r.levelDbm = t->spectrum.powerDbm[bin];
    r.color = t->color;
    return r;
}

void SpectrumPlot::setMarkers(const QVector<Marker>& markers) {
    markers_ = markers.first(std::min<qsizetype>(markers.size(), kMaxMarkers));
    selected_ = static_cast<int>(markers_.size()) - 1;
    update();
    emit markersChanged();
}

void SpectrumPlot::addMarker() {
    if (markers_.size() >= kMaxMarkers) return;
    Marker m;
    if (!traces_.isEmpty()) {
        const Trace& t = traces_.first();
        m.traceId = t.id;
        if (!t.spectrum.freqHz.empty()) m.freqHz = t.spectrum.freqHz[peakBin(t.spectrum)];
    }
    markers_.append(m);
    selected_ = static_cast<int>(markers_.size()) - 1;
    update();
    emit markersChanged();
}

void SpectrumPlot::removeMarker(int i) {
    if (i < 0 || i >= markers_.size()) return;
    markers_.removeAt(i);
    selected_ = std::min(selected_, static_cast<int>(markers_.size()) - 1);
    update();
    emit markersChanged();
}

void SpectrumPlot::clearMarkers() {
    markers_.clear();
    selected_ = -1;
    update();
    emit markersChanged();
}

void SpectrumPlot::selectMarker(int i) {
    if (i < 0 || i >= markers_.size() || i == selected_) return;
    selected_ = i;
    update();
    emit markersChanged();
}

void SpectrumPlot::setMarkerFrequency(int i, double freqHz) {
    if (i < 0 || i >= markers_.size()) return;
    const Trace* t = traceForMarker(i);
    if (t && !t->spectrum.freqHz.empty()) {
        freqHz = t->spectrum.freqHz[nearestBin(t->spectrum, freqHz)];  // snap to a bin
    }
    markers_[i].freqHz = freqHz;
    update();
    emit markersChanged();
}

void SpectrumPlot::setMarkerTrace(int i, int traceId) {
    if (i < 0 || i >= markers_.size()) return;
    markers_[i].traceId = traceId;
    setMarkerFrequency(i, markers_[i].freqHz);  // re-snap to the new trace's bins
}

void SpectrumPlot::markerToPeak(int i) {
    const Trace* t = traceForMarker(i);
    if (t && !t->spectrum.freqHz.empty()) setMarkerFrequency(i, t->spectrum.freqHz[peakBin(t->spectrum)]);
}

void SpectrumPlot::markerToMin(int i) {
    const Trace* t = traceForMarker(i);
    if (t && !t->spectrum.freqHz.empty()) setMarkerFrequency(i, t->spectrum.freqHz[valleyBin(t->spectrum)]);
}

void SpectrumPlot::markerToNextPeak(int i, bool toRight) {
    const Trace* t = traceForMarker(i);
    if (!t || t->spectrum.freqHz.empty()) return;
    const std::size_t from = nearestBin(t->spectrum, markers_[i].freqHz);
    setMarkerFrequency(i, t->spectrum.freqHz[nextPeakBin(t->spectrum, from, toRight)]);
}

int SpectrumPlot::markerNear(int pixelX) const {
    int best = -1;
    double bestDistance = kGrabPixels + 1;
    for (int i = 0; i < markers_.size(); ++i) {
        const Reading r = reading(i);
        if (!r.valid) continue;
        const double d = std::abs(xToPixel(r.freqHz) - pixelX);
        if (d < bestDistance) { bestDistance = d; best = i; }
    }
    return best;
}

// ---- Coordinates --------------------------------------------------------------

QRect SpectrumPlot::plotRect() const { return QRect(58, 12, canvasSize().width() - 70, canvasSize().height() - 52); }

double SpectrumPlot::xToPixel(double f) const {
    const QRect r = plotRect();
    return r.left() + (f - viewMin_) / (viewMax_ - viewMin_) * r.width();
}

double SpectrumPlot::pixelToFreq(double x) const {
    const QRect r = plotRect();
    return viewMin_ + (x - r.left()) / double(r.width()) * (viewMax_ - viewMin_);
}

double SpectrumPlot::yToPixel(double dbm) const {
    const QRect r = plotRect();
    return r.bottom() - (dbm - yMin_) / (yMax_ - yMin_) * r.height();
}

// ---- Painting ------------------------------------------------------------------

void SpectrumPlot::paintPlot(QPainter& p) {
    const QRect canvas(QPoint(0, 0), canvasSize());
    p.setRenderHint(QPainter::Antialiasing);
    p.setFont(pixelFont(11));
    p.fillRect(canvas, canvasColor(QPalette::Base));
    if (traces_.isEmpty()) {
        p.setPen(canvasColor(QPalette::PlaceholderText));
        p.drawText(canvas.adjusted(12, 0, -12, 0), Qt::AlignCenter | Qt::TextWordWrap, placeholder_);
        return;
    }
    drawAxes(p);
    drawTraces(p);
    drawLegend(p);
    drawMarkers(p);
    if (onSheet() || readingsOnPlot_) drawReadings(p);
    if (!onSheet()) drawCursor(p);
}

void SpectrumPlot::drawAxes(QPainter& p) const {
    const QRect r = plotRect();
    const QColor text = canvasColor(QPalette::Text);
    QColor grid = text;
    grid.setAlpha(40);

    const double yStep = niceStep(yMax_ - yMin_, 10);
    const int yDecimals = std::clamp(static_cast<int>(std::ceil(-std::log10(yStep) - 1e-9)), 0, 3);
    for (double y = std::ceil(yMin_ / yStep) * yStep; y <= yMax_ + 1e-9; y += yStep) {
        const double py = yToPixel(y);
        p.setPen(grid);
        p.drawLine(QPointF(r.left(), py), QPointF(r.right(), py));
        p.setPen(text);
        p.drawText(QRectF(0, py - 8, r.left() - 4, 16), Qt::AlignRight | Qt::AlignVCenter,
                   QString::number(y, 'f', yDecimals));
    }
    const double xStep = niceStep((viewMax_ - viewMin_) / 1e6, 8) * 1e6;
    const int decimals = decimalsForStep(xStep);
    for (double x = std::ceil(viewMin_ / xStep) * xStep; x <= viewMax_; x += xStep) {
        const double px = xToPixel(x);
        p.setPen(grid);
        p.drawLine(QPointF(px, r.top()), QPointF(px, r.bottom()));
        p.setPen(text);
        p.drawText(QRectF(px - 40, r.bottom() + 3, 80, 16), Qt::AlignCenter,
                   QString::number(x / 1e6, 'f', decimals));
    }
    p.setPen(text);
    p.drawRect(r);
    const QString note = !axisNote_.isEmpty()
                             ? axisNote_
                             : tr("RBW %1 kHz      Y: dBm per bin")
                                   .arg(traces_.first().spectrum.binWidthHz / 1e3, 0, 'f', 2);
    p.drawText(QRectF(r.left(), r.bottom() + 20, r.width(), 18), Qt::AlignCenter,
               (xTitle_.isEmpty() ? tr("Frequency (MHz)") : xTitle_) + "      " + note);
}

void SpectrumPlot::drawTraces(QPainter& p) const {
    p.save();
    const QRect r = plotRect();
    p.setClipRect(r);
    for (const Trace& t : traces_) {  // measured channels first, so traces stay on top
        for (const Band& band : t.bands) {
            QColor fill = t.color;
            fill.setAlpha(band.main ? 45 : 22);
            const double x1 = xToPixel(band.lowHz), x2 = xToPixel(band.highHz);
            p.fillRect(QRectF(x1, r.top(), x2 - x1, r.height()), fill);
            p.setPen(t.color);
            p.drawText(QRectF(x1, r.bottom() - 18, x2 - x1, 16), Qt::AlignCenter, band.label);
        }
    }
    for (const Trace& t : traces_) {
        const auto& f = t.spectrum.freqHz;
        const auto& power = t.spectrum.powerDbm;
        // Where many points share a pixel column only its first, lowest, highest and last are drawn:
        // it looks the same, and the schematic and the PDF stay light.
        QPolygonF line;
        for (std::size_t i = 0; i < f.size();) {
            const double column = std::floor(2.0 * xToPixel(f[i]));  // half a pixel: graphs may be magnified
            std::size_t end = i, low = i, high = i;
            for (; end < f.size() && std::floor(2.0 * xToPixel(f[end])) == column; ++end) {
                if (power[end] < power[low]) low = end;
                if (power[end] > power[high]) high = end;
            }
            std::size_t previous = f.size();
            for (std::size_t k : {i, std::min(low, high), std::max(low, high), end - 1}) {
                if (k != previous) line << QPointF(xToPixel(f[k]), yToPixel(power[k]));
                previous = k;
            }
            i = end;
        }
        p.setPen(QPen(t.color, 1.3, t.style));
        p.drawPolyline(line);
        if (t.showPoints) {
            p.setBrush(t.color);
            for (const QPointF& point : line) p.drawEllipse(point, 2.5, 2.5);
            p.setBrush(Qt::NoBrush);
        }
    }
    for (const Trace& t : traces_) {  // above all the lines
        for (const Trace::Callout& c : t.callouts) {
            const QPointF at(xToPixel(c.x), yToPixel(c.y));
            p.setPen(QPen(t.color, 1.8));
            p.drawEllipse(at, 5, 5);
            if (c.below) p.drawText(QRectF(at.x() + 8, at.y() - 10 + 14 * c.below, 160, 16), Qt::AlignLeft | Qt::AlignVCenter, c.text);
            else p.drawText(QRectF(at.x() - 168, at.y() - 20, 160, 16), Qt::AlignRight | Qt::AlignVCenter, c.text);
        }
    }
    p.restore();
}

void SpectrumPlot::drawLegend(QPainter& p) const {
    const QFontMetrics fm(pixelFont(11));
    const auto rows = std::count_if(traces_.begin(), traces_.end(), [](const Trace& t) { return t.inLegend; });
    int y = legendAtBottom_ ? plotRect().bottom() - 4 - static_cast<int>(rows) * (fm.height() + 2) : plotRect().top() + 6;
    for (const Trace& t : traces_) {
        if (!t.inLegend) continue;
        const int x = plotRect().right() - fm.horizontalAdvance(t.label) - 28;
        p.setPen(QPen(t.color, 3));
        p.drawLine(x, y + 7, x + 16, y + 7);
        p.setPen(canvasColor(QPalette::Text));
        p.drawText(x + 22, y + fm.ascent(), t.label);
        y += fm.height() + 2;
    }
}

void SpectrumPlot::drawMarkers(QPainter& p) const {
    const QRect r = plotRect();
    p.save();
    p.setClipRect(QRect(r.left() - 1, 0, r.width() + 2, canvasSize().height()));  // horizontal clip only
    const QColor text = canvasColor(QPalette::Text);
    for (int i = 0; i < markers_.size(); ++i) {
        const Reading rd = reading(i);
        if (!rd.valid) continue;
        const double px = xToPixel(rd.freqHz);
        if (px < r.left() || px > r.right()) continue;
        const double py = std::max<double>(yToPixel(rd.levelDbm), r.top() + 30);
        const bool selected = (i == selected_);

        if (selected) {
            p.setPen(QPen(rd.color, 1, Qt::DotLine));
            p.drawLine(QPointF(px, r.top()), QPointF(px, r.bottom()));
        }
        QPolygonF triangle;  // downward arrow whose tip touches the trace
        triangle << QPointF(px, py - 3) << QPointF(px - 6, py - 13) << QPointF(px + 6, py - 13);
        p.setPen(QPen(text, selected ? 2.0 : 1.0));
        p.setBrush(rd.color);
        p.drawPolygon(triangle);
        p.setPen(text);
        p.drawText(QRectF(px - 20, py - 29, 40, 16), Qt::AlignCenter, QString("M%1").arg(i + 1));
    }
    p.restore();
}

void SpectrumPlot::drawCursor(QPainter& p) const {
    const QRect r = plotRect();
    if (cursorX_ < r.left() || cursorX_ > r.right() || dragging_) return;

    const double freq = pixelToFreq(cursorX_);
    p.setPen(QPen(canvasColor(QPalette::Text), 1, Qt::DashLine));
    p.drawLine(cursorX_, r.top(), cursorX_, r.bottom());

    const QFontMetrics fm(pixelFont(11));
    int y = r.top() + 6;
    p.drawText(r.left() + 6, y + fm.ascent(), QString("%1 %2").arg(freq / 1e6, 0, 'f', xTitle_.isEmpty() ? 4 : 2).arg(xUnit_));
    for (const Trace& t : traces_) {
        const auto& f = t.spectrum.freqHz;
        if (!t.inLegend || f.empty() || freq < f.front() || freq > f.back()) continue;
        y += fm.height() + 2;
        p.setPen(t.color);
        p.drawText(r.left() + 6, y + fm.ascent(),
                   QString("%1 %2").arg(t.spectrum.powerDbm[nearestBin(t.spectrum, freq)], 0, 'f', 1).arg(yUnit_));
    }
}

void SpectrumPlot::drawReadings(QPainter& p) const {
    const QFontMetrics fm(pixelFont(11));
    int y = plotRect().top() + 6 + (onSheet() ? 0 : (fm.height() + 2) * static_cast<int>(traces_.size() + 1));  // below the cursor readings
    const int decimals = yUnit_ == "deg" ? 1 : 2;
    for (int i = 0; i < markers_.size(); ++i) {
        const Reading r = reading(i);
        if (!r.valid) continue;
        p.setPen(r.color);
        p.drawText(plotRect().left() + 6, y + fm.ascent(),
                   QString("M%1  %2 %3  %4 %5").arg(i + 1).arg(r.freqHz / 1e6, 0, 'f', 3).arg(xUnit_).arg(r.levelDbm, 0, 'f', decimals).arg(yUnit_));
        y += fm.height() + 2;
    }
}

// ---- Mouse ------------------------------------------------------------------

void SpectrumPlot::mousePressEvent(QMouseEvent* event) {
    const QPoint pos = event->position().toPoint();
    if (event->button() != Qt::LeftButton || traces_.isEmpty() || !plotRect().contains(pos)) return;

    const int hit = markerNear(pos.x());
    if (hit >= 0) {
        selectMarker(hit);  // grab an existing marker
    } else {
        if (markers_.isEmpty()) addMarker();
        setMarkerFrequency(selected_, pixelToFreq(pos.x()));
    }
    dragging_ = true;
}

void SpectrumPlot::mouseMoveEvent(QMouseEvent* event) {
    cursorX_ = event->position().toPoint().x();
    if (dragging_ && selected_ >= 0) setMarkerFrequency(selected_, pixelToFreq(cursorX_));
    update();
}

void SpectrumPlot::mouseReleaseEvent(QMouseEvent*) {
    dragging_ = false;
    update();
}

void SpectrumPlot::mouseDoubleClickEvent(QMouseEvent*) { showFullSpan(); }

void SpectrumPlot::wheelEvent(QWheelEvent* event) {
    if (traces_.isEmpty()) return;
    const double anchor = pixelToFreq(event->position().x());
    const double factor = std::pow(0.85, event->angleDelta().y() / 120.0);  // wheel up = zoom in
    double lo = anchor - (anchor - viewMin_) * factor;
    double hi = anchor + (viewMax_ - anchor) * factor;
    if (hi - lo < (dataMax_ - dataMin_) * kMinZoom) return;  // do not zoom past ~10000x
    lo = std::max(lo, dataMin_);
    hi = std::min(hi, dataMax_);
    viewMin_ = lo;
    viewMax_ = hi;
    zoomed_ = (lo > dataMin_ || hi < dataMax_);
    update();
    emit scaleChanged();
}

void SpectrumPlot::leaveEvent(QEvent*) {
    cursorX_ = -1;
    update();
}

}  // namespace rf
