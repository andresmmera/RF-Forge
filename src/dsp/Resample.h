#pragma once
/// \file Resample.h
/// \brief Sample-rate conversion and frequency shift onto a common window.
/// \ingroup dsp
///
/// Used by the combiner to add signals that were generated with different sample
/// rates and centre frequencies (for example three LTE channels of one band, or
/// two bands of a multiband repeater).

#include <cstddef>

#include "core/Signal.h"

namespace rf {

/// \brief Re-expresses `in` in a new window.
///
/// The signal is interpolated to `outSampleRateHz` with a Kaiser-windowed sinc
/// (32 taps, 256 phases with linear interpolation, > 70 dB image rejection), then
/// shifted by (in.centerFreqHz - outCenterHz) so that every spectral line keeps its
/// absolute RF frequency. The new window must contain the old one
/// (|shift| + in.fs/2 <= out.fs/2) and out.fs >= in.fs, otherwise aliasing occurs
/// (which is what the ADC block wants).
/// Average power is preserved. Real passband signals are interpolated only.
///
/// \param in                Signal to convert.
/// \param outSampleRateHz   Sample rate of the output window.
/// \param outCenterHz       RF frequency of baseband 0 Hz in the output window.
/// \param outLength         Number of output samples (samples beyond the input are zero).
Signal resampleAndShift(const Signal& in, double outSampleRateHz, double outCenterHz, std::size_t outLength);

}  // namespace rf
