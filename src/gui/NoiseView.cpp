#include "gui/NoiseView.h"

#include <algorithm>

#include <QComboBox>
#include <QHBoxLayout>
#include <QSignalBlocker>

namespace rf {

NoiseView::NoiseView() : InstrumentDisplay(SpectrumPlot::YScale{}) {
    quantity_ = new QComboBox;
    quantity_->setObjectName("noiseMode");
    quantity_->addItems({tr("Noise figure and gain (dB)"), tr("Noise temperature (K)")});
    controls_->insertWidget(0, quantity_);
    connect(quantity_, &QComboBox::currentIndexChanged, this, &NoiseView::rebuild);
    rebuild();
}

/// The analyzers that belong to this display come first, so their colours do not depend on the others.
void NoiseView::setSources(const std::vector<Source>& sources) {
    sources_ = sources;
    std::stable_partition(sources_.begin(), sources_.end(), [](const Source& s) { return s.shownByDefault; });
    rebuild();
}

QJsonObject NoiseView::state() const {
    QJsonObject o = InstrumentDisplay::state();
    if (quantity_->currentIndex() != 0) o["mode"] = quantity_->currentIndex();
    if (!otherScale_.automatic) o["yOther"] = scaleToJson(otherScale_);
    return o;
}

void NoiseView::setState(const QJsonObject& o) {
    sources_.clear();
    {
        const QSignalBlocker blocker(quantity_);
        quantity_->setCurrentIndex(std::clamp(o["mode"].toInt(0), 0, 1));
    }
    kelvin_ = quantity_->currentIndex() == 1;
    otherScale_ = scaleFromJson(o["yOther"].toObject(), defaultScale_);
    InstrumentDisplay::setState(o);
    rebuild();
}

void NoiseView::rebuild() {
    const bool kelvin = quantity_->currentIndex() == 1;
    QVector<Entry> entries;
    QVector<SpectrumPlot::Trace> traces;
    for (std::size_t i = 0; i < sources_.size(); ++i) {
        const NoiseSweep& sweep = sources_[i].sweep;
        const QString prefix = sources_.size() > 1 ? sweep.analyzerName + " " : QString();
        for (int gain = 0; gain < 2; ++gain) {
            const QColor color = QColor(gain ? "#1f77b4" : "#d62728").darker(100 + 45 * static_cast<int>(i));
            entries.append({QString("%1/%2").arg(sweep.analyzerId).arg(gain ? "gain" : "nf"),
                            prefix + (gain ? tr("Gain") : tr("Noise figure")), color, sources_[i].shownByDefault});
            if (!isShown(entries.last()) || (kelvin && gain)) continue;
            SpectrumPlot::Trace trace;
            trace.id = sweep.analyzerId * 100 + gain;
            trace.label = kelvin ? prefix + tr("Noise temperature") : entries.last().label;
            trace.color = color;
            trace.spectrum.freqHz = sweep.freqHz;
            trace.spectrum.binWidthHz = sweep.freqHz[1] - sweep.freqHz[0];
            trace.spectrum.powerDbm = gain ? sweep.gainDb : sweep.noiseFigureDb;
            if (kelvin) std::transform(sweep.noiseFigureDb.begin(), sweep.noiseFigureDb.end(), trace.spectrum.powerDbm.begin(), noiseTemperatureK);
            traces.append(trace);
        }
    }
    setEntries(entries);
    plot_->setPlaceholderText(entries.isEmpty() ? tr("Press Run network analysis (F6).\n\nThe cell needs a Noise Figure Analyzer block with a device wired between its ports.")
                                                : tr("Tick a trace in the Traces list to draw it here."));
    plot_->setYAxis(kelvin ? "K" : "dB", kelvin ? tr("Noise temperature at the input (K)") : tr("Noise figure and gain (dB)"), /*fitToData=*/true);
    if (kelvin_ != kelvin) {  // each quantity keeps its own vertical scale
        kelvin_ = kelvin;
        const SpectrumPlot::YScale previous = plot_->yScale();
        plot_->setYScale(otherScale_);
        otherScale_ = previous;
    }
    plot_->setTraces(traces);
}

}  // namespace rf
