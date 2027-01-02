#include "gui/ChannelPanel.h"

#include <cmath>

#include <QHeaderView>
#include <QLabel>
#include <QTableWidget>
#include <QVBoxLayout>

namespace rf {
namespace {

QTableWidgetItem* cell(const QString& text, const QColor& color = QColor(),
                       Qt::Alignment alignment = Qt::AlignRight | Qt::AlignVCenter) {
    auto* item = new QTableWidgetItem(text);
    item->setFlags(item->flags() & ~Qt::ItemIsEditable);
    item->setTextAlignment(alignment);
    if (color.isValid()) item->setForeground(color);
    return item;
}

QString number(double value, int decimals) {
    return std::isnan(value) ? QString("out of span") : QString::number(value, 'f', decimals);
}

}  // namespace

ChannelPanel::ChannelPanel(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    table_ = new QTableWidget(0, 7);
    table_->setHorizontalHeaderLabels({tr("Scope"), tr("Channel"), tr("Center (MHz)"), tr("BW (MHz)"),
                                       tr("Power (dBm)"), tr("ACLR (dB)"), tr("EVM")});
    table_->verticalHeader()->hide();
    table_->setSelectionMode(QAbstractItemView::NoSelection);
    // The scope name takes the free space; numeric columns fit their content.
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    layout->addWidget(table_, 1);

    hint_ = new QLabel(tr("Select a Scope block and choose a \"Channel / ACLR\" setup in its properties "
                          "(e.g. LTE 20 MHz) to measure channel power and adjacent-channel leakage. "
                          "Measured bands are shaded in the plot. ACLR = channel power - adjacent power. EVM is switched on in the same place."));
    hint_->setWordWrap(true);
    layout->addWidget(hint_);
}

void ChannelPanel::setMeasurements(const QVector<ScopeMeasurement>& measurements) {
    table_->setRowCount(0);
    int row = 0;
    for (const ScopeMeasurement& sm : measurements) {
        for (const ChannelResult& c : sm.measurement.channels) {
            table_->insertRow(row);
            table_->setItem(row, 0, cell(sm.scopeName, sm.color, Qt::AlignLeft | Qt::AlignVCenter));
            table_->setItem(row, 1, cell(c.label, QColor(), Qt::AlignLeft | Qt::AlignVCenter));
            table_->setItem(row, 2, cell(QString::number(c.centerHz / 1e6, 'f', 3)));
            table_->setItem(row, 3, cell(QString::number(c.bandwidthHz / 1e6, 'f', 3)));
            table_->setItem(row, 4, cell(number(c.powerDbm, 2)));
            table_->setItem(row, 5, cell(c.isMain ? QString("—") : number(c.aclrDb, 2)));
            table_->setItem(row, 6, cell(c.isMain && !sm.evm.isEmpty() ? sm.evm : QString("—")));
            ++row;
        }
    }
    hint_->setVisible(measurements.isEmpty());
}

}  // namespace rf
