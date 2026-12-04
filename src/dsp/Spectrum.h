#pragma once
/// \file Spectrum.h
/// Spectrum-analyser style power spectrum estimate (Welch method).

#include <cstddef>
#include <vector>

#include "core/Signal.h"

namespace rf {

/// Also used for non-spectrum sweeps (S-parameters): then `powerDbm` holds the
/// plotted value (dB or degrees) and `binWidthHz` the frequency step.
struct Spectrum {
    std::vector<double> freqHz;    ///< Absolute RF frequency of each bin, ascending.
    std::vector<double> powerDbm;  ///< Power contained in each bin.
    double binWidthHz = 0.0;       ///< Resolution bandwidth (bin spacing).
    double centerHz = 0.0;         ///< Frequency of baseband 0 Hz (0 for real signals).
};

/// Estimates the spectrum of `signal` with a Hann-windowed, 50 % overlapped,
/// averaged FFT of `fftSize` points (power of two).
///
/// Real signals (Signal::isReal) give a single-sided spectrum 0..fs/2 with the
/// negative-frequency half folded in, so a tone reads its true power.
///
/// Calibration: the linear sum of all bins equals the signal's average power,
/// so a CW tone on a bin centre reads (about) its true power spread over the
/// 3 bins of the Hann main lobe.
Spectrum computeSpectrum(const Signal& signal, std::size_t fftSize);

/// Index of the bin closest to `freqHz` (clamped to the valid range).
std::size_t nearestBin(const Spectrum& spectrum, double freqHz);

/// Index of the highest bin.
std::size_t peakBin(const Spectrum& spectrum);

/// Finds the nearest peak to the right/left of bin `from`. A peak is a local
/// maximum that rises at least `excursionDb` above the lowest level passed on
/// the way, which skips noise ripple. Returns `from` if there is none.
std::size_t nextPeakBin(const Spectrum& spectrum, std::size_t from, bool toRight,
                        double excursionDb = 6.0);

/// Index of the lowest bin (e.g. a return-loss dip or a notch).
std::size_t valleyBin(const Spectrum& spectrum);

/// Integrated power (dBm) between f1 and f2 (order is free). Each bin covers
/// one bin width centred on its frequency; edge bins count by their overlap.
double bandPowerDbm(const Spectrum& spectrum, double f1Hz, double f2Hz);

}  // namespace rf
