#include "gui/SParamView.h"

#include <algorithm>
#include <cmath>

#include <QComboBox>
#include <QHBoxLayout>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>

#include "gui/SmithChart.h"
#include "gui/SpectrumPlot.h"

namespace rf {
namespace {

const char* const kNames[4] = {"S11", "S21", "S12", "S22"};
const char* const kColors[4] = {"#1f77b4", "#d62728", "#2ca02c", "#ff7f0e"};

const std::vector<Complex>& parameter(const SParamSweep& s, int index) {
    switch (index) {
        case 0: return s.s11;
        case 1: return s.s21;
        case 2: return s.s12;
        default: return s.s22;
    }
}

}  // namespace

SParamView::SParamView() : InstrumentDisplay(SpectrumPlot::YScale{}) {
    display_ = new QComboBox;
    display_->setObjectName("networkMode");
    display_->addItems({tr("Magnitude (dB)"), tr("Phase (deg)"), tr("Smith chart (S11, S22)")});
    controls_->insertWidget(0, display_);

    smith_ = new SmithChart;
    stack_ = new QStackedWidget;
    splitter_->insertWidget(0, stack_);
    stack_->addWidget(plot_);
    stack_->addWidget(smith_);
    splitter_->setStretchFactor(0, 1);
    splitter_->setStretchFactor(1, 0);
    splitter_->setSizes({680, 400});

    connect(display_, &QComboBox::currentIndexChanged, this, &SParamView::rebuild);
    rebuild();
}

/// The analyzers that belong to this display come first, so their colours do not depend on the others.
void SParamView::setSources(const std::vector<Source>& sources) {
    sources_ = sources;
    std::stable_partition(sources_.begin(), sources_.end(), [](const Source& s) { return s.shownByDefault; });
    rebuild();
}

QJsonObject SParamView::state() const {
    QJsonObject o = InstrumentDisplay::state();
    if (display_->currentIndex() != 0) o["mode"] = display_->currentIndex();
    if (!otherScale_.automatic) o["yOther"] = scaleToJson(otherScale_);
    return o;
}

void SParamView::setState(const QJsonObject& o) {
    sources_.clear();
    {
        const QSignalBlocker blocker(display_);
        display_->setCurrentIndex(std::clamp(o["mode"].toInt(0), 0, 2));
    }
    phase_ = display_->currentIndex() == 1;
    otherScale_ = scaleFromJson(o["yOther"].toObject(), defaultScale_);
    InstrumentDisplay::setState(o);
    rebuild();
}

void SParamView::rebuild() {
    const int mode = display_->currentIndex();  // 0 magnitude, 1 phase, 2 Smith
    stack_->setCurrentIndex(mode == 2 ? 1 : 0);
    const bool several = sources_.size() > 1;

    QVector<Entry> entries;
    QVector<SpectrumPlot::Trace> traces;
    QVector<SmithChart::Curve> curves;
    for (std::size_t si = 0; si < sources_.size(); ++si) {
        const SParamSweep& sweep = sources_[si].sweep;
        if (sweep.freqHz.empty()) continue;
        for (int p = 0; p < 4; ++p) {
            const QColor color = QColor(kColors[p]).darker(100 + 45 * static_cast<int>(si));
            const QString label = several ? QString("%1 %2").arg(sweep.analyzerName, kNames[p]) : QString(kNames[p]);
            entries.append({QString("%1/%2").arg(sweep.analyzerId).arg(kNames[p]), label, color,
                            sources_[si].shownByDefault && p < 2});  // S11 and S21 by default
            if (!isShown(entries.last())) continue;
            const std::vector<Complex>& values = parameter(sweep, p);

            if (mode == 2) {
                if (p == 0 || p == 3) curves.append({label, color, sweep.freqHz, values});
                continue;
            }
            SpectrumPlot::Trace trace;
            trace.id = sweep.analyzerId * 10 + p;
            trace.label = label;
            trace.color = color;
            trace.spectrum.freqHz = sweep.freqHz;
            trace.spectrum.binWidthHz = sweep.freqHz.size() > 1 ? sweep.freqHz[1] - sweep.freqHz[0] : 1.0;
            for (const Complex& v : values) {
                trace.spectrum.powerDbm.push_back(mode == 0 ? 20.0 * std::log10(std::max(std::abs(v), 1e-6))
                                                            : std::arg(v) * 180.0 / kPi);
            }
            traces.append(trace);
        }
    }
    setEntries(entries);
    plot_->setPlaceholderText(entries.isEmpty() ? tr("Add a Network Analyzer block with a device wired between its ports,\n"
                                                     "then press Run network analysis (F6).")
                                                : tr("Tick a trace in the Traces list to draw it here."));
    plot_->setYAxis(mode == 1 ? "deg" : "dB", mode == 1 ? tr("Phase (degrees)") : tr("Magnitude (dB)"),
                    /*fitToData=*/true);
    if (phase_ != (mode == 1)) {  // magnitude and phase each keep their own vertical scale
        phase_ = !phase_;
        const SpectrumPlot::YScale previous = plot_->yScale();
        plot_->setYScale(otherScale_);
        otherScale_ = previous;
    }
    plot_->setTraces(traces);
    smith_->setCurves(curves);
}

}  // namespace rf
