#pragma once
/// \file Signal.h
/// A block of complex baseband samples plus the metadata needed to place it
/// on an absolute frequency axis.

#include <complex>
#include <vector>

#include "core/Units.h"

namespace rf {

using Sample = std::complex<double>;

/// Complex baseband signal.
///
/// Sample x[n] represents the RF waveform  sqrt(2) * Re{ x[n] * exp(j 2 pi fc t) }
/// so that mean(|x|^2) equals the average power in Watts (1 ohm convention,
/// which cancels out because we only ever work with power ratios).
struct Signal {
    std::vector<Sample> samples;
    double sampleRateHz = 0.0;  ///< Complex sample rate = simulated bandwidth.
    double centerFreqHz = 0.0;  ///< RF frequency corresponding to baseband 0 Hz.

    /// Real passband mode (for wideband systems such as CATV). The samples are
    /// the real RF waveform itself: imaginary parts are zero, centerFreqHz is 0
    /// and sampleRateHz must exceed twice the highest frequency. Even-order
    /// distortion (CSO, IM2) is then exact because every product that falls
    /// inside 0..fs/2 is generated. mean(x^2) is still the power in Watts.
    bool isReal = false;

    /// True when the signal carries thermal noise (the source was set to "Thermal
    /// noise: On"). Blocks then add their own noise according to their noise
    /// figure, so noise floors, SNR and sensitivity come out right.
    bool noiseEnabled = false;

    /// Whether mixers add the phase noise of their LO. Off for the measurement of intercept points.
    bool phaseNoiseEnabled = true;

    /// Mean of |x|^2 in watts.
    double averagePowerWatts() const {
        if (samples.empty()) return 0.0;
        double sum = 0.0;
        for (const Sample& s : samples) sum += std::norm(s);
        return sum / static_cast<double>(samples.size());
    }
    /// Average power in dBm.
    double averagePowerDbm() const { return wattsToDbm(averagePowerWatts()); }
};

}  // namespace rf
