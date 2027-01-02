#include "gui/ScaleBar.h"

#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>

#include "gui/SpectrumPlot.h"

namespace rf {

ScaleBar::ScaleBar(SpectrumPlot* plot, QWidget* parent) : QWidget(parent), plot_(plot) {
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    auto addSpin = [&](const QString& label, const QString& name, double low, double high, int decimals, const QString& tip) {
        auto* spin = new QDoubleSpinBox;
        spin->setObjectName(name);
        spin->setDecimals(decimals);
        spin->setRange(low, high);
        spin->setKeyboardTracking(false);  // apply a typed value when it is complete
        spin->setToolTip(tip);
        row->addWidget(new QLabel(label));
        row->addWidget(spin);
        return spin;
    };

    auto_ = new QCheckBox(tr("Auto Y"));
    auto_->setObjectName("scaleAuto");
    auto_->setToolTip(tr("Follow the data. Switch off to keep the vertical scale fixed between runs."));
    row->addWidget(auto_);
    top_ = addSpin(tr("Top"), "scaleTop", -1000, 1000, 1, tr("Level at the top of the plot"));
    range_ = addSpin(tr("Range"), "scaleRange", 0.1, 1000, 1, tr("Vertical span of the plot"));
    top_->setSingleStep(5);
    range_->setSingleStep(10);
    row->addSpacing(12);
    start_ = addSpin(tr("Start"), "scaleStart", -1e6, 1e6, 4, tr("Lowest frequency shown"));
    stop_ = addSpin(tr("Stop"), "scaleStop", -1e6, 1e6, 4, tr("Highest frequency shown"));
    for (QDoubleSpinBox* spin : {start_, stop_}) {
        spin->setStepType(QAbstractSpinBox::AdaptiveDecimalStepType);
    }
    auto* full = new QPushButton(tr("Full span"));
    full->setToolTip(tr("Show the whole frequency range of the traces"));
    row->addWidget(full);

    connect(auto_, &QCheckBox::toggled, this, [this](bool on) {
        plot_->setYScale({on, plot_->yTop(), plot_->yRange()});  // switching off freezes the present view
    });
    connect(top_, &QDoubleSpinBox::valueChanged, this,
            [this](double top) { plot_->setYScale({false, top, plot_->yRange()}); });
    connect(range_, &QDoubleSpinBox::valueChanged, this, [this](double range) {
        // A spectrum can follow the peak with any range; an axis fitted to the data becomes fixed.
        plot_->setYScale({auto_->isChecked() && !plot_->fitsYToData(), plot_->yTop(), range});
    });
    connect(start_, &QDoubleSpinBox::valueChanged, this, [this] { editFrequency(true); });
    connect(stop_, &QDoubleSpinBox::valueChanged, this, [this] { editFrequency(false); });
    connect(full, &QPushButton::clicked, plot_, &SpectrumPlot::showFullSpan);
    connect(plot_, &SpectrumPlot::scaleChanged, this, &ScaleBar::refresh);
    refresh();
}

/// If the new start lies above the stop (or the reverse), the other end moves along and the span is kept.
void ScaleBar::editFrequency(bool startEdited) {
    const double span = plot_->viewStopHz() - plot_->viewStartHz();
    double lo = startEdited ? start_->value() * 1e6 : plot_->viewStartHz();
    double hi = startEdited ? plot_->viewStopHz() : stop_->value() * 1e6;
    if (lo >= hi) (startEdited ? hi : lo) = startEdited ? lo + span : hi - span;
    plot_->setFrequencyRange(lo, hi);
    refresh();  // restores the numbers if the plot refused the range
}

void ScaleBar::refresh() {
    const QSignalBlocker b1(auto_), b2(top_), b3(range_), b4(start_), b5(stop_);
    const QString unit = plot_->yUnit();
    auto_->setChecked(plot_->yScale().automatic);
    top_->setSuffix(" " + unit);
    range_->setSuffix(unit == "dBm" ? QString(" dB") : " " + unit);
    for (QDoubleSpinBox* spin : {start_, stop_}) spin->setSuffix(" " + plot_->xUnit());
    top_->setValue(plot_->yTop());
    range_->setValue(plot_->yRange());
    const bool hasData = !plot_->traces().isEmpty();
    start_->setEnabled(hasData);
    stop_->setEnabled(hasData);
    if (hasData) {
        start_->setValue(plot_->viewStartHz() / 1e6);
        stop_->setValue(plot_->viewStopHz() / 1e6);
    }
}

}  // namespace rf
