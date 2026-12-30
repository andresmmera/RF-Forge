#include "gui/SpectrumDisplay.h"

#include <QTabWidget>

namespace rf {

SpectrumDisplay::SpectrumDisplay(double rangeDb) : InstrumentDisplay({true, 0.0, rangeDb}) {
    channels_ = new ChannelPanel;
    side_->addTab(channels_, tr("Channel / ACLR"));
    rebuild();
}

void SpectrumDisplay::setSources(const QVector<Source>& sources) {
    sources_ = sources;
    rebuild();
}

void SpectrumDisplay::rebuild() {
    QVector<Entry> entries;
    QVector<SpectrumPlot::Trace> traces;
    QVector<ScopeMeasurement> measurements;
    for (const Source& s : sources_) {
        entries.append({QString::number(s.trace.id), s.trace.label, s.trace.color, s.shownByDefault});
        if (!isShown(entries.last())) continue;
        traces.append(s.trace);
        measurements += s.measurements;
    }
    setEntries(entries);
    plot_->setPlaceholderText(sources_.isEmpty() ? tr("Add Scope blocks, connect them to any output, then press Run (F5).")
                                                 : tr("Tick a trace in the Traces list to draw it here."));
    plot_->setTraces(traces);
    channels_->setMeasurements(measurements);
}

}  // namespace rf
