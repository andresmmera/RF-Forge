#include "gui/SpectrumDisplay.h"

#include <QHBoxLayout>
#include <QSplitter>
#include <QTabWidget>

#include "gui/MarkerPanel.h"

namespace rf {

SpectrumDisplay::SpectrumDisplay(QWidget* parent) : QWidget(parent) {
    plot_ = new SpectrumPlot;
    markers_ = new MarkerPanel(plot_);
    channels_ = new ChannelPanel;

    auto* side = new QTabWidget;
    side->setMinimumWidth(430);
    side->addTab(markers_, tr("Markers"));
    side->addTab(channels_, tr("Channel / ACLR"));

    auto* splitter = new QSplitter(Qt::Horizontal);
    splitter->addWidget(plot_);
    splitter->addWidget(side);
    splitter->setStretchFactor(0, 5);
    splitter->setStretchFactor(1, 4);
    splitter->setSizes({800, 600});

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(splitter);
}

void SpectrumDisplay::setTraces(const QVector<SpectrumPlot::Trace>& traces, const QVector<ScopeMeasurement>& measurements) {
    plot_->setTraces(traces);
    channels_->setMeasurements(measurements);
}

}  // namespace rf
