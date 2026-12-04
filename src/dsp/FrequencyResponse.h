#pragma once
/// \file FrequencyResponse.h
/// \brief Applies a frequency-dependent gain to a signal with an FFT.
/// \ingroup dsp
///
/// Shared by the filter, cable, tilt, path-loss and S-parameter-file code, so
/// each of them only has to say what its response is.

#include <functional>

#include "core/Signal.h"
#include "dsp/TwoPort.h"

namespace rf {

/// \brief Multiplies the spectrum by H(f), f = absolute RF frequency.
///
/// H is given for f >= 0 only; for negative absolute frequencies the
/// conjugate H*(-f) is used, so real passband signals stay real. The signal is
/// zero-padded so the filter tail does not wrap around. Works for complex
/// baseband and real passband signals.
Signal applyComplexResponse(const Signal& input, const std::function<Complex(double)>& response);

/// \brief Same for a real, zero-phase amplitude response A(|f|).
Signal applyAmplitudeResponse(const Signal& input, const std::function<double(double)>& amplitude);

}  // namespace rf
