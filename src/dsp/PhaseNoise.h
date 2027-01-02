#pragma once
/// \file PhaseNoise.h
/// \brief Phase noise of a local oscillator locked by a PLL.
/// \ingroup dsp
///
/// The single-sideband noise L(f) is flat inside the loop bandwidth fL and falls 20 dB per
/// decade beyond it:
///
///     L(f) = L(1 MHz) (1 + (1 MHz / fL)^2) / (1 + (f / fL)^2)
///
/// Two numbers of a data sheet describe it: the level at 1 MHz offset and the loop bandwidth.

#include <cstddef>
#include <vector>

namespace rf {

/// \brief Phase noise of an oscillator.
struct PhaseNoise {
    double dbcPerHzAt1MHz = -200.0;
    double loopBandwidthHz = 100e3;

    bool isOn() const { return dbcPerHzAt1MHz > -199.9; }
    /// L(f), linear (1/Hz), at an offset in Hz.
    double density(double offsetHz) const;
    /// RMS phase error over all offsets, in radians.
    double rmsRadians() const;
    /// \brief Random phase in radians for every sample.
    std::vector<double> generate(std::size_t count, double sampleRateHz, unsigned seed) const;
};

}  // namespace rf
