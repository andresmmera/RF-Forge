#pragma once
/// \file OfdmGenerator.h
/// Generates LTE / 5G-NR *like* downlink waveforms: random QAM data on the
/// occupied subcarriers, IFFT, normal cyclic prefix.
///
/// This reproduces the spectral occupancy, subcarrier spacing and the
/// peak-to-average power ratio that matter for linearity analysis. It is not
/// a full protocol-compliant signal (no reference signals, no TX windowing).
/// For protocol-accurate signals use the IQ-file source with a capture from
/// srsRAN, OpenAirInterface, an SDR, etc.

#include <vector>

#include <QString>
#include <QStringList>

#include "core/Signal.h"

namespace rf {

/// \brief Numerology and options of the OFDM generator.
struct OfdmConfig {
    int baseFftSize = 2048;           ///< FFT size at the standard sample rate.
    int usedSubcarriers = 1200;       ///< Occupied subcarriers (even, DC excluded).
    double subcarrierSpacingHz = 15e3;
    int oversampling = 4;             ///< Extra bandwidth so spectral regrowth is visible.
    int qamOrder = 16;                ///< 4, 16, 64 or 256.
    int symbolCount = 50;             ///< OFDM symbols to generate.
    double cyclicPrefixFraction = 144.0 / 2048.0;  ///< Cyclic prefix / useful symbol (LTE normal CP; Wi-Fi uses 1/4 or 1/16).
    unsigned seed = 1;                ///< Random data seed (reproducible output).
};

namespace OfdmPresets {
/// Names such as "LTE 20 MHz"; fills baseFftSize/usedSubcarriers/spacing only.
QStringList names();
OfdmConfig byName(const QString& name);
}  // namespace OfdmPresets

/// \brief The data of generateOfdm(): for every symbol the QAM points, of unit mean power, of the
/// subcarriers +1, -1, +2, -2, ...
std::vector<std::vector<Sample>> ofdmSymbols(const OfdmConfig& config);

/// \param config        Numerology, QAM order, oversampling and length.
/// \param centerFreqHz  RF centre frequency stored in the signal.
/// \param powerDbm      Average power the generated signal is scaled to.
/// \throws std::invalid_argument for inconsistent configurations.
Signal generateOfdm(const OfdmConfig& config, double centerFreqHz, double powerDbm);

}  // namespace rf
