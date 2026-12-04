#include "gui/SParamView.h"

#include <cmath>

#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "gui/MarkerPanel.h"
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

SParamView::SParamView(QWidget* parent) : QWidget(parent) {
    auto* root = new QHBoxLayout(this);
    auto* left = new QVBoxLayout;
    root->addLayout(left, 3);

    auto* controls = new QHBoxLayout;
    controls->addWidget(new QLabel(tr("Display")));
    display_ = new QComboBox;
    display_->addItems({tr("Magnitude (dB)"), tr("Phase (deg)"), tr("Smith chart (S11, S22)")});
    controls->addWidget(display_);
    for (int i = 0; i < 4; ++i) {
        parameterBoxes_[i] = new QCheckBox(kNames[i]);
        parameterBoxes_[i]->setChecked(i == 0 || i == 1);  // S11 and S21 by default
        parameterBoxes_[i]->setStyleSheet(QString("QCheckBox { color: %1; font-weight: bold; }").arg(kColors[i]));
        controls->addWidget(parameterBoxes_[i]);
        connect(parameterBoxes_[i], &QCheckBox::toggled, this, &SParamView::rebuild);
    }
    controls->addStretch(1);
    left->addLayout(controls);

    plot_ = new SpectrumPlot;
    plot_->setPlaceholderText(tr("Add a Network Analyzer block with a device wired between its ports,\n"
                                 "then press Run network analysis (F6)."));
    smith_ = new SmithChart;
    stack_ = new QStackedWidget;
    stack_->addWidget(plot_);
    stack_->addWidget(smith_);
    left->addWidget(stack_, 1);

    markers_ = new MarkerPanel(plot_);
    root->addWidget(markers_, 2);

    connect(display_, &QComboBox::currentIndexChanged, this, &SParamView::rebuild);
    rebuild();
}

void SParamView::setSweeps(const std::vector<SParamSweep>& sweeps) {
    sweeps_ = sweeps;
    rebuild();
}

void SParamView::rebuild() {
    const int mode = display_->currentIndex();  // 0 magnitude, 1 phase, 2 Smith
    stack_->setCurrentIndex(mode == 2 ? 1 : 0);
    const bool several = sweeps_.size() > 1;

    QVector<SpectrumPlot::Trace> traces;
    QVector<SmithChart::Curve> curves;
    for (std::size_t si = 0; si < sweeps_.size(); ++si) {
        const SParamSweep& sweep = sweeps_[si];
        for (int p = 0; p < 4; ++p) {
            if (!parameterBoxes_[p]->isChecked() || sweep.freqHz.empty()) continue;
            const QColor color = QColor(kColors[p]).darker(100 + 45 * static_cast<int>(si));
            const QString label = several ? QString("%1 %2").arg(sweep.analyzerName, kNames[p]) : QString(kNames[p]);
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
    plot_->setYAxis(mode == 1 ? "deg" : "dB", mode == 1 ? tr("Phase (degrees)") : tr("Magnitude (dB)"),
                    /*fitToData=*/true);
    plot_->setTraces(traces);
    smith_->setCurves(curves);
}

}  // namespace rf
