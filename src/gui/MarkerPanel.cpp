#include "gui/MarkerPanel.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include "gui/SpectrumPlot.h"

namespace rf {
namespace {

QTableWidgetItem* readOnlyItem(const QString& text) {
    auto* item = new QTableWidgetItem(text);
    item->setFlags(item->flags() & ~Qt::ItemIsEditable);
    return item;
}

}  // namespace

MarkerPanel::MarkerPanel(SpectrumPlot* plot, QWidget* parent) : QWidget(parent), plot_(plot) {
    auto* layout = new QVBoxLayout(this);

    // Buttons act on the selected marker.
    auto* buttons = new QHBoxLayout;
    auto addButton = [&](const QString& text, const QString& tip, auto action) {
        auto* b = new QPushButton(text);
        b->setToolTip(tip);
        buttons->addWidget(b);
        connect(b, &QPushButton::clicked, this, action);
    };
    addButton(tr("Add"), tr("Add a marker on the highest peak"), [this] { plot_->addMarker(); });
    addButton(tr("Remove"), tr("Remove the selected marker"),
              [this] { plot_->removeMarker(plot_->selectedMarker()); });
    addButton(tr("Peak"), tr("Move the selected marker to the highest peak"),
              [this] { plot_->markerToPeak(ensureSelectedMarker()); });
    addButton(tr("Min"), tr("Move the selected marker to the lowest point"),
              [this] { plot_->markerToMin(ensureSelectedMarker()); });
    addButton(tr("◀ Peak"), tr("Next peak to the left"),
              [this] { plot_->markerToNextPeak(ensureSelectedMarker(), false); });
    addButton(tr("Peak ▶"), tr("Next peak to the right"),
              [this] { plot_->markerToNextPeak(ensureSelectedMarker(), true); });
    layout->addLayout(buttons);

    table_ = new QTableWidget(0, 6);
    table_->setHorizontalHeaderLabels({tr("#"), tr("Trace"), tr("Freq (MHz)"), tr("Level"),
                                       tr("Δ Freq (MHz)"), tr("Δ Level")});
    table_->verticalHeader()->hide();
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);  // trace selector takes the slack
    layout->addWidget(table_, 1);

    bandPowerLabel_ = new QLabel;
    bandPowerLabel_->setWordWrap(true);
    layout->addWidget(bandPowerLabel_);
    auto* hint = new QLabel(tr("Click the plot to place the selected marker; drag to move it; "
                               "wheel zooms; double-click resets zoom. Double-click a frequency to type it."));
    hint->setWordWrap(true);
    layout->addWidget(hint);

    // Editing a frequency cell moves the marker.
    connect(table_, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* item) {
        if (updating_ || item->column() != 2) return;
        bool ok = false;
        const double mhz = item->text().toDouble(&ok);
        if (ok) plot_->setMarkerFrequency(item->row(), mhz * 1e6);
        else scheduleRefresh();  // restore the previous text
    });
    connect(table_, &QTableWidget::itemSelectionChanged, this, [this] {
        if (!updating_ && table_->currentRow() >= 0) plot_->selectMarker(table_->currentRow());
    });
    connect(plot_, &SpectrumPlot::markersChanged, this, &MarkerPanel::scheduleRefresh);
    refresh();
}

int MarkerPanel::ensureSelectedMarker() {
    if (plot_->selectedMarker() < 0) plot_->addMarker();
    return plot_->selectedMarker();
}

void MarkerPanel::scheduleRefresh() {
    if (refreshPending_) return;
    refreshPending_ = true;
    QTimer::singleShot(0, this, &MarkerPanel::refresh);
}

void MarkerPanel::refresh() {
    refreshPending_ = false;
    updating_ = true;

    const QString unit = plot_->yUnit();  // "dBm" for spectra, "dB"/"deg" for S-parameters
    const QString x = plot_->isFrequencyAxis() ? tr("Freq (MHz)") : tr("Input (%1)").arg(plot_->xUnit());
    table_->setHorizontalHeaderLabels({tr("#"), tr("Trace"), x, tr("Level (%1)").arg(unit),
                                       "Δ " + x, tr("Δ Level (%1)").arg(unit == "dBm" ? "dB" : unit)});
    table_->setRowCount(0);  // also deletes the cell widgets
    const int count = plot_->markerCount();
    table_->setRowCount(count);
    const SpectrumPlot::Reading reference = plot_->reading(0);  // marker 1 is the delta reference

    for (int i = 0; i < count; ++i) {
        const SpectrumPlot::Reading r = plot_->reading(i);
        table_->setItem(i, 0, readOnlyItem(QString("M%1").arg(i + 1)));

        auto* combo = new QComboBox;
        for (const SpectrumPlot::Trace& t : plot_->traces()) combo->addItem(t.label, t.id);
        if (const auto* trace = plot_->traceForMarker(i)) combo->setCurrentIndex(combo->findData(trace->id));
        connect(combo, &QComboBox::activated, this,
                [this, i, combo](int index) { plot_->setMarkerTrace(i, combo->itemData(index).toInt()); });
        table_->setCellWidget(i, 1, combo);

        auto* freq = new QTableWidgetItem(r.valid ? QString::number(r.freqHz / 1e6, 'f', 4) : "-");
        table_->setItem(i, 2, freq);  // editable
        table_->setItem(i, 3, readOnlyItem(r.valid ? QString::number(r.levelDbm, 'f', 2) : "-"));

        const bool showDelta = i > 0 && r.valid && reference.valid;
        table_->setItem(i, 4, readOnlyItem(showDelta ? QString("%1").arg((r.freqHz - reference.freqHz) / 1e6, 0, 'f', 4) : "—"));
        table_->setItem(i, 5, readOnlyItem(showDelta ? QString("%1").arg(r.levelDbm - reference.levelDbm, 0, 'f', 2) : "—"));
    }
    if (plot_->selectedMarker() >= 0) table_->selectRow(plot_->selectedMarker());

    // Integrated power between M1 and M2 (e.g. channel power or ACLR measurements).
    bandPowerLabel_->clear();
    const SpectrumPlot::Reading second = plot_->reading(1);
    if (plot_->isFrequencyAxis() && unit == "dBm" && count >= 2 && reference.valid && second.valid) {
        const double dbm = bandPowerDbm(plot_->traceForMarker(0)->spectrum, reference.freqHz, second.freqHz);
        bandPowerLabel_->setText(tr("Band power M1–M2 on %1: %2 dBm (span %3 MHz)")
                                     .arg(plot_->traceForMarker(0)->label)
                                     .arg(dbm, 0, 'f', 2)
                                     .arg(std::abs(second.freqHz - reference.freqHz) / 1e6, 0, 'f', 4));
    }
    updating_ = false;
}

}  // namespace rf
