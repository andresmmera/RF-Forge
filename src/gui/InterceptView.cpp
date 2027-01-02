#include "gui/InterceptView.h"

#include <algorithm>

namespace rf {
namespace {

constexpr double kStepDb = 0.5;  ///< Of the straight lines, so that markers can move along them.

QColor orderColor(int n) {
    switch (n) {
        case 1: return "#1f77b4";
        case 2: return "#2ca02c";
        case 3: return "#d62728";
        case 5: return "#ff7f0e";
        default: return "#9467bd";
    }
}

}  // namespace

InterceptView::InterceptView() : InstrumentDisplay(SpectrumPlot::YScale{}) {
    plot_->setXAxis(tr("Input power per tone (dBm)"), "dBm");
    plot_->setLegendAtBottom(true);
    plot_->setYAxis("dBm", tr("Output power (dBm)"), /*fitToData=*/true);
    rebuild();
}

/// The meters that belong to this display come first, so their colours do not depend on the others.
void InterceptView::setSources(const std::vector<Source>& sources) {
    sources_ = sources;
    std::stable_partition(sources_.begin(), sources_.end(), [](const Source& s) { return s.shownByDefault; });
    rebuild();
}

void InterceptView::setState(const QJsonObject& state) {
    sources_.clear();
    InstrumentDisplay::setState(state);
    rebuild();
}

void InterceptView::rebuild() {
    QVector<Entry> entries;
    QVector<SpectrumPlot::Trace> traces;
    for (std::size_t i = 0; i < sources_.size(); ++i) {
        const InterceptResult& r = sources_[i].result;
        const QString prefix = sources_.size() > 1 ? r.meterName + ": " : QString();
        struct Line { int n; double level; };  // power at the output for the input power of the meter
        std::vector<Line> lines = {{1, r.outputDbm}};
        for (const InterceptResult::Order& o : r.orders) lines.push_back({o.n, o.productDbm});

        QVector<Entry> own;
        double stop = r.inputDbm + 10.0;
        for (const Line& line : lines) {
            own.append({QString("%1/%2").arg(r.meterId).arg(line.n == 1 ? QString("tone") : QString("im%1").arg(line.n)),
                        prefix + (line.n == 1 ? tr("Tone") : tr("IM%1").arg(line.n)), orderColor(line.n).darker(100 + 45 * static_cast<int>(i)),
                        sources_[i].shownByDefault});
            if (const auto* o = r.order(line.n); o && isShown(own.last())) stop = std::max(stop, o->iipDbm + 12.0);
        }
        entries += own;
        const double bottom = r.outputDbm - 150.0;  // weaker products would only compress the picture
        for (std::size_t k = 0; k < lines.size(); ++k) {
            if (!isShown(own[static_cast<qsizetype>(k)])) continue;
            const Line& line = lines[k];
            SpectrumPlot::Trace measured;
            measured.id = r.meterId * 100 + 2 * line.n;
            measured.label = own[static_cast<qsizetype>(k)].label;
            measured.color = own[static_cast<qsizetype>(k)].color;
            measured.showPoints = true;
            SpectrumPlot::Trace ideal = measured;  // drawn first, below the measurement
            ideal.id += 1;
            ideal.label = tr("%1, extrapolated").arg(measured.label);
            ideal.inLegend = false;
            ideal.showPoints = false;
            ideal.style = Qt::DashLine;
            const InterceptResult::Order* order = r.order(line.n);
            const double end = order ? std::max(r.inputDbm, order->iipDbm + 5.0) : stop;  // just past the crossing
            for (double x = r.inputDbm - 20.0; x <= end + 1e-9; x += kStepDb) {
                const double y = line.level + line.n * (x - r.inputDbm);
                if (y < bottom) continue;
                ideal.spectrum.freqHz.push_back(x * 1e6);  // the plot divides its x axis by 1e6
                ideal.spectrum.powerDbm.push_back(y);
            }
            if (order) {  // those of order 5 and 7 are close to that of order 3: written below
                ideal.callouts.append({order->iipDbm * 1e6, order->oipDbm, QString("OIP%1 %2 dBm").arg(line.n).arg(order->oipDbm, 0, 'f', 1), line.n >= 5 ? (line.n - 3) / 2 : 0});
            }
            for (const InterceptResult::Curve& c : r.curves) {
                if (c.n != line.n) continue;
                for (std::size_t p = 0; p < c.inputDbm.size(); ++p) {
                    if (c.outputDbm[p] < bottom) continue;
                    measured.spectrum.freqHz.push_back(c.inputDbm[p] * 1e6);
                    measured.spectrum.powerDbm.push_back(c.outputDbm[p]);
                }
            }
            if (measured.spectrum.freqHz.empty() && line.level >= bottom) {  // IM2 is measured at one power only
                measured.spectrum.freqHz = {r.inputDbm * 1e6};
                measured.spectrum.powerDbm = {line.level};
            }
            for (SpectrumPlot::Trace* t : {&ideal, &measured}) {
                if (t->spectrum.freqHz.empty()) continue;
                t->spectrum.binWidthHz = t->spectrum.freqHz.size() > 1 ? t->spectrum.freqHz[1] - t->spectrum.freqHz[0] : 1e6;
                traces.append(*t);
            }
        }
    }
    setEntries(entries);
    plot_->setPlaceholderText(entries.isEmpty() ? tr("Press Run network analysis (F6).\n\nThe cell needs an Intercept Point Meter block with a device wired between its ports.")
                                                : tr("Tick a trace in the Traces list to draw it here."));
    plot_->setTraces(traces);
}

}  // namespace rf
