#include "gui/CascadePanel.h"

#include <cmath>

#include <QHeaderView>
#include <QLabel>
#include <QTableWidget>
#include <QVBoxLayout>

namespace rf {
namespace {

QString db(double v, int decimals = 2) {
    return std::isinf(v) ? QString("∞") : QString::number(v, 'f', decimals);
}

QTableWidgetItem* item(const QString& text, bool right = true, bool bold = false) {
    auto* it = new QTableWidgetItem(text);
    it->setFlags(it->flags() & ~Qt::ItemIsEditable);
    it->setTextAlignment((right ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter);
    if (bold) {
        QFont f = it->font();
        f.setBold(true);
        it->setFont(f);
    }
    return it;
}

}  // namespace

CascadePanel::CascadePanel(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    table_ = new QTableWidget(0, 9);
    table_->setHorizontalHeaderLabels({tr("Stage"), tr("f (MHz)"), tr("Gain"), tr("NF"), tr("Σ Gain"), tr("Σ NF"),
                                       tr("Σ OIP3"), tr("Σ OP1dB"), tr("Type")});
    table_->verticalHeader()->hide();
    table_->setSelectionMode(QAbstractItemView::NoSelection);
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    layout->addWidget(table_, 1);
    hint_ = new QLabel(tr("Connect a Source through blocks to a Scope. The budget lists gain, noise figure "
                          "(Friis) and intercept points, cumulated stage by stage. Σ = cumulative up to and "
                          "including the stage; gains in dB, intercepts in dBm (output referred)."));
    hint_->setWordWrap(true);
    layout->addWidget(hint_);
}

void CascadePanel::setResults(const std::vector<CascadeResult>& results) {
    table_->setRowCount(0);
    int row = 0;
    for (const CascadeResult& r : results) {
        table_->insertRow(row);  // heading row spanning all columns
        table_->setItem(row, 0, item(tr("%1 → %2   (input noise floor %3 dBm/Hz)")
                                         .arg(r.sourceName, r.scopeName)
                                         .arg(r.inputNoiseDbmPerHz, 0, 'f', 1), false, true));
        table_->setSpan(row, 0, 1, 9);
        ++row;
        for (const CascadeStage& s : r.stages) {
            table_->insertRow(row);
            table_->setItem(row, 0, item(s.name, false));
            table_->setItem(row, 1, item(QString::number(s.frequencyHz / 1e6, 'g', 8)));
            table_->setItem(row, 2, item(db(s.spec.gainDb)));
            table_->setItem(row, 3, item(db(s.spec.noiseFigureDb)));
            table_->setItem(row, 4, item(db(s.cumGainDb)));
            table_->setItem(row, 5, item(db(s.cumNoiseFigureDb)));
            table_->setItem(row, 6, item(db(s.cumOip3Dbm, 1)));
            table_->setItem(row, 7, item(db(s.cumOp1dBDbm, 1)));
            table_->setItem(row, 8, item(s.type, false));
            ++row;
        }
    }
    hint_->setVisible(results.empty());
}

}  // namespace rf
