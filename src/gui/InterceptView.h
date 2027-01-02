#pragma once
/// \file InterceptView.h
/// \brief Display of the intercept point meters: output power of a tone and of its products versus the
/// input power, on logarithmic axes. See InstrumentDisplay for the trace list, scale and markers.
/// \ingroup gui
///
/// Solid lines with dots are measurements. Dashed lines extrapolate the values at the input power of the
/// meter with slope 1 (tone) and n (product of order n); they cross at the intercept point of order n.

#include <vector>

#include "core/InterceptAnalysis.h"
#include "gui/InstrumentDisplay.h"

namespace rf {

/// \brief Intercept point meter display.
class InterceptView : public InstrumentDisplay {
    Q_OBJECT
public:
    /// The result of one meter, offered to this display.
    struct Source {
        InterceptResult result;
        bool shownByDefault = false;  ///< The meter selects this display.
    };

    InterceptView();

    void setSources(const std::vector<Source>& sources);
    void setState(const QJsonObject& state) override;

private:
    void rebuild() override;

    std::vector<Source> sources_;
};

}  // namespace rf
