#pragma once
/// \file SpectrumDisplay.h
/// \brief One spectrum-analyzer window: scope traces, markers and channel measurements.
/// \ingroup gui
///
/// Every Scope selects the display in which its trace appears by default ("Spectrum 1",
/// "Spectrum 2", ...); see InstrumentDisplay for the trace list, scale and markers.

#include <QVector>

#include "gui/ChannelPanel.h"
#include "gui/InstrumentDisplay.h"

namespace rf {

/// \brief One spectrum-analyzer window (see the file description).
class SpectrumDisplay : public InstrumentDisplay {
    Q_OBJECT
public:
    /// A scope trace offered to this display.
    struct Source {
        SpectrumPlot::Trace trace;
        bool shownByDefault = false;  ///< The scope selects this display.
        QVector<ScopeMeasurement> measurements;  ///< Empty if the scope measures no channel.
    };

    /// \param rangeDb default vertical range.
    explicit SpectrumDisplay(double rangeDb);

    void setSources(const QVector<Source>& sources);

private:
    void rebuild() override;

    QVector<Source> sources_;
    ChannelPanel* channels_;
};

}  // namespace rf
