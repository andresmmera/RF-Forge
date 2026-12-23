#pragma once
/// \file SpectrumDisplay.h
/// \brief One spectrum-analyzer window: a plot with its own markers and measurement table.
/// \ingroup gui
///
/// Every Scope selects the display in which its trace appears ("Spectrum 1", "Spectrum 2", ...).
/// The main window creates one SpectrumDisplay per name in use and shows each in a dock
/// widget that can be tabbed, moved or floated like a separate window.

#include <QVector>
#include <QWidget>

#include "gui/ChannelPanel.h"
#include "gui/SpectrumPlot.h"

namespace rf {

class MarkerPanel;

/// \brief One spectrum-analyzer window: plot, markers and channel table (see the file description).
class SpectrumDisplay : public QWidget {
    Q_OBJECT
public:
    explicit SpectrumDisplay(QWidget* parent = nullptr);

    /// \brief Shows the given traces and channel measurements (markers are kept).
    void setTraces(const QVector<SpectrumPlot::Trace>& traces, const QVector<ScopeMeasurement>& measurements);
    void setDynamicRangeDb(double db) { plot_->setDynamicRangeDb(db); }
    void clearMarkers() { plot_->clearMarkers(); }
    SpectrumPlot* plot() const { return plot_; }

private:
    SpectrumPlot* plot_;
    MarkerPanel* markers_;
    ChannelPanel* channels_;
};

}  // namespace rf
