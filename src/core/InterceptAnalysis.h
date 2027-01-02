#pragma once
/// \file InterceptAnalysis.h
/// \brief Two-tone measurement of the intercept points of a device under test.
/// \ingroup core
///
/// For every Intercept Point Meter the device is the path of blocks wired between its two
/// ports (findDevicePath). Two tones, f1 and f2, go through the time-domain models of
/// these blocks, without noise, and the power of each intermodulation product is read at
/// the output. An order n product grows n dB per dB, so from one input power
///
///     OIPn = P + (P - Pn) / (n - 1),     IIPn = OIPn - gain
///
/// where P is the output power of one tone and Pn that of the product. This holds while
/// the device is well below compression; the log warns when it does not.
///
/// Products: n = 3, 5, 7 next to the tones (2 f2 - f1, 3 f2 - 2 f1, 4 f2 - 3 f1 and their
/// mirror images; the stronger of the two counts), measured with the envelope models, as
/// for a modulated carrier. n = 2 at f1 + f2, measured with the real waveform; not
/// possible through a mixer.

#include <vector>

#include <QString>
#include <QStringList>

#include "core/Circuit.h"

namespace rf {

/// \brief Result of one meter.
struct InterceptResult {
    /// \brief One intermodulation product.
    struct Order {
        int n = 0;
        double freqHz = 0.0;  ///< Of the product at the output.
        double productDbm = 0.0;
        double oipDbm = 0.0;
        double iipDbm = 0.0;
    };
    /// \brief Output power of a tone (n = 1) or of an odd-order product versus the input power of each tone.
    struct Curve {
        int n = 1;
        std::vector<double> inputDbm, outputDbm;  ///< Evenly spaced; only inputs at which the product can be measured.
    };
    int meterId = 0;
    QString meterName;
    double inputDbm = 0.0;   ///< Per tone.
    double outputDbm = 0.0;  ///< Per tone.
    double gainDb = 0.0;
    std::vector<Order> orders;  ///< Those whose product could be measured, in ascending order.

    std::vector<Curve> curves;  ///< From 20 dB below the input power of the meter up into compression.

    /// The order n, or nullptr if its product could not be measured.
    const Order* order(int n) const;
    /// Two lines for the block on the sheet.
    QString reading() const;
};

/// \brief Results and log produced by runInterceptAnalysis().
struct InterceptAnalysisResult {
    std::vector<InterceptResult> results;  ///< One per meter that could be evaluated.
    QStringList log;                       ///< Path descriptions, values, notes, errors.
};

/// \brief Runs every Intercept Point Meter of the circuit. Never throws; problems go to the log.
InterceptAnalysisResult runInterceptAnalysis(const Circuit& circuit);

}  // namespace rf
