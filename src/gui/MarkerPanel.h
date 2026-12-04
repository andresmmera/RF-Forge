#pragma once
/// \file MarkerPanel.h
/// Table and buttons that control and read out the markers of a SpectrumPlot:
/// trace selection, editable frequency, level, delta to marker 1, peak search
/// and the band power between markers 1 and 2.

#include <QWidget>

class QLabel;
class QTableWidget;

namespace rf {

class SpectrumPlot;

/// \brief Marker table and buttons for a SpectrumPlot.
class MarkerPanel : public QWidget {
    Q_OBJECT
public:
    explicit MarkerPanel(SpectrumPlot* plot, QWidget* parent = nullptr);

private:
    /// Rebuilds the table on the next event-loop turn. Deferred (and merged)
    /// because edits come from widgets that the rebuild deletes.
    void scheduleRefresh();
    void refresh();
    int ensureSelectedMarker();

    SpectrumPlot* plot_;
    QTableWidget* table_;
    QLabel* bandPowerLabel_;
    bool refreshPending_ = false;
    bool updating_ = false;  ///< Ignore table signals caused by refresh().
};

}  // namespace rf
