#pragma once
/// \file Evm.h
/// \brief Error vector magnitude of an OFDM signal of the program's own sources.
/// \ingroup dsp
///
/// The receiver knows the transmitted data, as a test instrument does. It moves the channel
/// to 0 Hz, filters it, takes the FFT of every symbol (the window starts in the middle of the
/// cyclic prefix) and corrects what every real receiver corrects:
///   * the response of the channel, one complex gain per subcarrier for the whole signal
///     (least squares), so the ripple of a filter or a delay does not count as error;
///   * the phase common to all the subcarriers of a symbol.
/// What is left between the received points and the sent ones is the error vector:
///
///     EVM = sqrt( mean |received - sent|^2 / mean |sent|^2 )
///
/// The gains are estimated from the same symbols, which hides 1/S of the error power with S
/// symbols; the result is corrected for it.

#include <vector>

#include "core/Signal.h"
#include "dsp/OfdmGenerator.h"

namespace rf {

/// \brief EVM and received constellation.
struct EvmResult {
    double evm = 0.0;              ///< As a fraction (0.05 = 5 %).
    std::vector<Sample> points;    ///< Corrected constellation points, at most some thousands; the sent ones have unit mean power.
    int qamOrder = 4;
    double evmDb() const;
};

/// \brief Demodulates the signal that generateOfdm() made from `config`, now at `channelHz`.
/// A mirrored spectrum (LO above the RF) is recognized.
/// \throws std::runtime_error if the signal is too short or the channel is outside its window.
EvmResult measureEvm(const Signal& signal, double channelHz, const OfdmConfig& config);

}  // namespace rf
