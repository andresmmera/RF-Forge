#include "gui/SpectrumDisplay.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QTabWidget>

namespace rf {

SpectrumDisplay::SpectrumDisplay(double rangeDb) : InstrumentDisplay({true, 0.0, rangeDb}) {
    channels_ = new ChannelPanel;
    side_->addTab(channels_, tr("Channel / ACLR"));
    view_ = new QComboBox;
    view_->setObjectName("spectrumMode");
    view_->addItems({tr("Spectrum"), tr("Constellation")});
    controls_->insertWidget(0, view_);
    constellation_ = new ConstellationPlot;
    stack_ = new QStackedWidget;
    splitter_->insertWidget(0, stack_);
    stack_->addWidget(plot_);
    stack_->addWidget(constellation_);
    splitter_->setStretchFactor(0, 1);
    splitter_->setStretchFactor(1, 0);
    splitter_->setSizes({680, 400});
    connect(view_, &QComboBox::currentIndexChanged, this, &SpectrumDisplay::rebuild);
    rebuild();
}

PlotCanvas* SpectrumDisplay::visiblePlot() const {
    if (view_->currentIndex() == 1) return constellation_;
    return plot_;
}

QJsonObject SpectrumDisplay::state() const {
    QJsonObject o = InstrumentDisplay::state();
    if (view_->currentIndex() != 0) o["mode"] = view_->currentIndex();
    return o;
}

void SpectrumDisplay::setState(const QJsonObject& o) {
    sources_.clear();
    {
        const QSignalBlocker blocker(view_);
        view_->setCurrentIndex(o["mode"].toInt(0) == 1 ? 1 : 0);
    }
    InstrumentDisplay::setState(o);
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
    QVector<ConstellationPlot::Cloud> clouds;
    for (const Source& s : sources_) {
        entries.append({QString::number(s.trace.id), s.trace.label, s.trace.color, s.shownByDefault});
        if (!isShown(entries.last())) continue;
        traces.append(s.trace);
        measurements += s.measurements;
        clouds += s.constellation;
    }
    setEntries(entries);
    plot_->setPlaceholderText(sources_.isEmpty() ? tr("Add Scope blocks, connect them to any output, then press Run (F5).")
                                                 : tr("Tick a trace in the Traces list to draw it here."));
    plot_->setTraces(traces);
    channels_->setMeasurements(measurements);
    constellation_->setClouds(clouds);
    stack_->setCurrentIndex(view_->currentIndex());
}

}  // namespace rf
