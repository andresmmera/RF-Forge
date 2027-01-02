#include "gui/SweepWindow.h"

#include <algorithm>

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressDialog>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

#include "gui/SpectrumPlot.h"

namespace rf {

SweepWindow::SweepWindow() {
    setAttribute(Qt::WA_QuitOnClose, false);  // the program ends with the main window
    setWindowTitle(tr("Parameter sweep - RF-Forge"));
    resize(900, 560);

    auto combo = [](const char* name) {
        auto* c = new QComboBox;
        c->setObjectName(name);
        c->setSizeAdjustPolicy(QComboBox::AdjustToContents);
        return c;
    };
    auto number = [](const char* name) {
        auto* box = new QDoubleSpinBox;
        box->setObjectName(name);
        box->setKeyboardTracking(false);
        box->setStepType(QAbstractSpinBox::AdaptiveDecimalStepType);
        return box;
    };
    block_ = combo("sweepBlock");
    parameter_ = combo("sweepParameter");
    quantity_ = combo("sweepQuantity");
    start_ = number("sweepStart");
    stop_ = number("sweepStop");
    points_ = new QSpinBox;
    points_->setObjectName("sweepPoints");
    points_->setRange(2, 201);
    points_->setValue(11);
    run_ = new QPushButton(tr("Run sweep"));
    for (const SweepQuantityInfo& q : sweepQuantities()) quantity_->addItem(q.name, q.key);
    quantity_->setCurrentIndex(1);

    auto* setup = new QHBoxLayout;
    auto add = [&](QHBoxLayout* row, const QString& label, QWidget* widget) {
        row->addWidget(new QLabel(label));
        row->addWidget(widget);
    };
    add(setup, tr("Block"), block_);
    add(setup, tr("Parameter"), parameter_);
    add(setup, tr("from"), start_);
    add(setup, tr("to"), stop_);
    add(setup, tr("Points"), points_);
    setup->addWidget(run_);
    setup->addStretch(1);
    auto* show = new QHBoxLayout;
    add(show, tr("Show"), quantity_);
    message_ = new QLabel;
    show->addWidget(message_, 1);

    plot_ = new SpectrumPlot;
    plot_->setReadingsOnPlot(true);
    auto* root = new QVBoxLayout(this);
    root->addLayout(setup);
    root->addLayout(show);
    root->addWidget(plot_, 1);

    connect(block_, &QComboBox::activated, this, [this] {
        fillParameters();
        suggestRange();
        store();
    });
    connect(parameter_, &QComboBox::activated, this, [this] {
        suggestRange();
        store();
    });
    for (QDoubleSpinBox* box : {start_, stop_}) connect(box, &QDoubleSpinBox::valueChanged, this, &SweepWindow::store);
    connect(points_, &QSpinBox::valueChanged, this, &SweepWindow::store);
    connect(quantity_, &QComboBox::currentIndexChanged, this, [this] {
        store();
        draw();
    });
    connect(run_, &QPushButton::clicked, this, &SweepWindow::run);
    draw();
}

const Parameter* SweepWindow::parameter() const {
    const Block* block = cell_ ? cell_->circuit.block(block_->currentData().toInt()) : nullptr;
    if (!block) return nullptr;
    for (const Parameter& p : block->parameters()) {
        if (p.key == parameter_->currentData().toString()) return &p;
    }
    return nullptr;
}

void SweepWindow::setCell(Project::Cell* cell) {
    const bool other = cell != cell_ || (cell && cell->name != cellName_);
    cell_ = cell && cell->circuit.level() == CellLevel::System ? cell : nullptr;
    cellName_ = cell_ ? cell_->name : QString();
    setEnabled(cell_);
    if (other) {
        result_ = {};
        draw();
    }

    const QSignalBlocker b1(block_), b2(parameter_), b3(start_), b4(stop_), b5(points_), b6(quantity_);
    block_->clear();
    if (!cell_) return parameter_->clear();
    for (const auto& b : cell_->circuit.blocks()) {
        const auto& list = b->parameters();
        if (b->kind() == Block::Kind::Scope || b->isTwoPortInstrument()) continue;
        if (std::any_of(list.begin(), list.end(), [](const Parameter& p) { return p.type == Parameter::Type::Number; })) block_->addItem(b->name(), b->id());
    }
    const QJsonObject& s = cell_->sweep;
    block_->setCurrentIndex(std::max(0, block_->findData(s["block"].toInt())));
    fillParameters();
    const int stored = parameter_->findData(s["parameter"].toString());
    if (stored >= 0) parameter_->setCurrentIndex(stored);
    suggestRange();
    if (stored >= 0 && block_->currentData().toInt() == s["block"].toInt()) {
        start_->setValue(s["from"].toDouble());
        stop_->setValue(s["to"].toDouble());
    }
    points_->setValue(s["points"].toInt(11));
    quantity_->setCurrentIndex(std::max(0, quantity_->findData(s["show"].toString("channel"))));
}

void SweepWindow::fillParameters() {
    const QSignalBlocker blocker(parameter_);
    const QVariant previous = parameter_->currentData();
    parameter_->clear();
    const Block* block = cell_ ? cell_->circuit.block(block_->currentData().toInt()) : nullptr;
    if (!block) return;
    for (const Parameter& p : block->parameters()) {
        if (p.type == Parameter::Type::Number && block->shouldShowParameter(p.key)) parameter_->addItem(p.label, p.key);
    }
    parameter_->setCurrentIndex(std::max(0, parameter_->findData(previous)));
}

/// Around the present value: 10 dB to each side, or half to one and a half times the value.
void SweepWindow::suggestRange() {
    const Parameter* p = parameter();
    if (!p) return;
    const QSignalBlocker b1(start_), b2(stop_);
    const double value = p->value.toDouble();
    const double reach = p->unit.startsWith("dB") || value == 0.0 ? 10.0 : std::abs(value) / 2.0;
    for (QDoubleSpinBox* box : {start_, stop_}) {
        box->setDecimals(p->decimals);
        box->setRange(p->minimum, p->maximum);
        box->setSuffix(p->unit.isEmpty() ? QString() : " " + p->unit);
    }
    start_->setValue(value - reach);
    stop_->setValue(value + reach);
}

void SweepWindow::store() {
    if (!cell_) return;
    cell_->sweep = QJsonObject{{"block", block_->currentData().toInt()}, {"parameter", parameter_->currentData().toString()},
                               {"from", start_->value()}, {"to", stop_->value()}, {"points", points_->value()},
                               {"show", quantity_->currentData().toString()}};
}

void SweepWindow::run() {
    const Parameter* p = parameter();
    if (!p) return;
    store();
    const SweepSetup setup{block_->currentData().toInt(), p->key, start_->value(), stop_->value(), points_->value()};
    axisUnit_ = p->unit;
    axisTitle_ = QString("%1: %2%3").arg(block_->currentText(), p->label, p->unit.isEmpty() ? QString() : " (" + p->unit + ")");
    try {
        const int count = static_cast<int>(sweepValues(cell_->circuit, setup).size());
        QProgressDialog progress(tr("Simulating…"), tr("Stop"), 0, count, this);
        progress.setWindowModality(Qt::ApplicationModal);  // the circuit must not change meanwhile
        progress.setMinimumDuration(500);
        result_ = runParameterSweep(cell_->circuit, setup, fftSize_, [&](int i) {
            progress.setValue(i);
            return !progress.wasCanceled();
        });
        message_->setText(result_.log.isEmpty() ? QString() : result_.log.first());
    } catch (const std::exception& e) {
        result_ = {};
        message_->setText(QString::fromUtf8(e.what()));
    }
    draw();
}

void SweepWindow::draw() {
    static const QList<QColor> colors = {"#1f77b4", "#d62728", "#2ca02c", "#ff7f0e", "#9467bd", "#8c564b", "#e377c2", "#17becf"};
    const SweepQuantityInfo& shown = sweepQuantities()[static_cast<std::size_t>(std::max(0, quantity_->currentIndex()))];
    QVector<SpectrumPlot::Trace> traces;
    for (const SweepCurve& c : result_.curves) {
        if (c.quantity != shown.quantity || c.x.size() < 2) continue;
        SpectrumPlot::Trace t;
        t.id = c.scopeId;
        t.label = c.scopeName;
        t.color = colors[c.scopeId % colors.size()];
        for (double x : c.x) t.spectrum.freqHz.push_back(x * 1e6);  // the plot divides its x axis by 1e6
        t.spectrum.binWidthHz = t.spectrum.freqHz[1] - t.spectrum.freqHz[0];
        t.spectrum.powerDbm = c.y;
        t.showPoints = true;
        traces.append(t);
    }
    plot_->setPlaceholderText(result_.curves.empty()
                                  ? tr("Choose a parameter and its range, then press Run sweep.\n\nThe results are measured at the scopes of the schematic.")
                                  : tr("No scope measures this. Channel power and ACLR need a waveform in \"Channel / ACLR\" of the scope,\nand the EVM its own switch below it."));
    plot_->setXAxis(axisTitle_, axisUnit_);
    plot_->setYAxis(shown.unit, shown.name + " (" + shown.unit + ")", /*fitToData=*/true);
    plot_->setTraces(traces);
}

}  // namespace rf
