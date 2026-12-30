#include "gui/InstrumentDisplay.h"

#include <QCloseEvent>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QListWidget>
#include <QPixmap>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTabWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include "gui/MarkerPanel.h"
#include "gui/ScaleBar.h"

namespace rf {

InstrumentDisplay::InstrumentDisplay(const SpectrumPlot::YScale& defaultScale) : defaultScale_(defaultScale) {
    setAttribute(Qt::WA_QuitOnClose, false);  // the program ends with the main window
    resize(1080, 560);

    plot_ = new SpectrumPlot;
    plot_->setYScale(defaultScale_);

    controls_ = new QHBoxLayout;
    controls_->addWidget(new ScaleBar(plot_));
    controls_->addStretch(1);
    auto* placeButton = new QToolButton;
    placeButton->setText(tr("Place in schematic"));
    placeButton->setToolTip(tr("Add a graph with this plot to the sheet of the open cell"));
    controls_->addWidget(placeButton);
    connect(placeButton, &QToolButton::clicked, this, &InstrumentDisplay::placeRequested);
    auto* panelButton = new QToolButton;
    panelButton->setText(tr("Side panel"));
    panelButton->setToolTip(tr("Show or hide the trace list and the marker table"));
    panelButton->setCheckable(true);
    panelButton->setChecked(true);
    controls_->addWidget(panelButton);

    auto* tracePage = new QWidget;
    auto* traceLayout = new QVBoxLayout(tracePage);
    traceList_ = new QListWidget;
    traceList_->setObjectName("traceList");
    traceLayout->addWidget(traceList_, 1);
    auto* hint = new QLabel(tr("Tick the traces to draw in this display. A trace can be in several displays."));
    hint->setWordWrap(true);
    traceLayout->addWidget(hint);

    side_ = new QTabWidget;
    side_->setMinimumWidth(400);
    side_->addTab(tracePage, tr("Traces"));
    side_->addTab(new MarkerPanel(plot_), tr("Markers"));

    splitter_ = new QSplitter(Qt::Horizontal);
    splitter_->addWidget(plot_);
    splitter_->addWidget(side_);
    splitter_->setStretchFactor(0, 1);
    splitter_->setStretchFactor(1, 0);
    splitter_->setSizes({680, 400});

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);
    root->addLayout(controls_);
    root->addWidget(splitter_, 1);

    connect(panelButton, &QToolButton::toggled, side_, &QWidget::setVisible);
    connect(traceList_, &QListWidget::itemChanged, this, [this](QListWidgetItem* item) {
        const Entry& entry = entries_[traceList_->row(item)];
        const bool shown = item->checkState() == Qt::Checked;
        if (shown == entry.shownByDefault) choices_.remove(entry.key);
        else choices_[entry.key] = shown;
        rebuild();
    });
}

void InstrumentDisplay::setEntries(const QVector<Entry>& entries) {
    entries_ = entries;
    const QSignalBlocker blocker(traceList_);
    // Lines are reused: this also runs while the list reports a changed tick.
    while (traceList_->count() > entries.size()) delete traceList_->takeItem(traceList_->count() - 1);
    while (traceList_->count() < entries.size()) traceList_->addItem(new QListWidgetItem);
    for (int i = 0; i < entries.size(); ++i) {
        QListWidgetItem* item = traceList_->item(i);
        QPixmap swatch(14, 14);
        swatch.fill(entries[i].color);
        item->setIcon(swatch);
        item->setText(entries[i].label);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
        item->setCheckState(isShown(entries[i]) ? Qt::Checked : Qt::Unchecked);
    }
}

void InstrumentDisplay::resetTraceChoice(int blockId) {
    const QString id = QString::number(blockId);
    choices_.removeIf([&](const auto& choice) { return choice.key().section('/', 0, 0) == id; });
    rebuild();
}

bool InstrumentDisplay::hasTraces() const {
    for (const Entry& entry : entries_) {
        if (isShown(entry)) return true;
    }
    return false;
}

void InstrumentDisplay::closeEvent(QCloseEvent* event) {
    event->accept();
    emit closedByUser();
}

// ---- Settings ---------------------------------------------------------------------

QJsonObject InstrumentDisplay::scaleToJson(const SpectrumPlot::YScale& s) {
    return {{"auto", s.automatic}, {"top", s.top}, {"range", s.range}};
}

SpectrumPlot::YScale InstrumentDisplay::scaleFromJson(const QJsonObject& o, const SpectrumPlot::YScale& fallback) {
    SpectrumPlot::YScale s;
    s.automatic = o["auto"].toBool(fallback.automatic);
    s.top = o["top"].toDouble(fallback.top);
    s.range = o["range"].toDouble(fallback.range);
    return s.range > 0.0 ? s : fallback;
}

QJsonObject InstrumentDisplay::state() const {
    QJsonObject o;
    if (!choices_.isEmpty()) {
        QJsonObject traces;
        for (auto it = choices_.begin(); it != choices_.end(); ++it) traces[it.key()] = it.value();
        o["traces"] = traces;
    }
    const SpectrumPlot::YScale y = plot_->yScale();
    if (!y.automatic || y.range != defaultScale_.range) o["y"] = scaleToJson(y);
    if (plot_->isZoomed()) o["x"] = QJsonArray{plot_->viewStartHz(), plot_->viewStopHz()};
    if (plot_->markerCount() > 0) {
        QJsonArray markers;
        for (const SpectrumPlot::Marker& m : plot_->markers()) markers.append(QJsonObject{{"trace", m.traceId}, {"freqHz", m.freqHz}});
        o["markers"] = markers;
    }
    return o;
}

void InstrumentDisplay::setState(const QJsonObject& o) {
    plot_->setTraces({});  // first: the old traces must not constrain the new view
    choices_.clear();
    const QJsonObject traces = o["traces"].toObject();
    for (auto it = traces.begin(); it != traces.end(); ++it) choices_[it.key()] = it.value().toBool();
    plot_->setYScale(scaleFromJson(o["y"].toObject(), defaultScale_));
    const QJsonArray x = o["x"].toArray();
    if (x.size() == 2) plot_->setFrequencyRange(x[0].toDouble(), x[1].toDouble());
    else plot_->showFullSpan();
    QVector<SpectrumPlot::Marker> markers;
    for (const QJsonValue& v : o["markers"].toArray()) markers.append({v["trace"].toInt(-1), v["freqHz"].toDouble()});
    plot_->setMarkers(markers);
}

}  // namespace rf
