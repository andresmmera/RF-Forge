#pragma once
/// \file Noise.h
/// \brief Thermal noise generation (kT0 and noise-figure based).
/// \ingroup dsp

#include "core/Signal.h"

namespace rf {

constexpr double kBoltzmann = 1.380649e-23;             ///< J/K
constexpr double kReferenceTemperatureK = 290.0;        ///< IEEE standard noise temperature T0
constexpr double kT0 = kBoltzmann * kReferenceTemperatureK;  ///< W/Hz, = -174 dBm/Hz

/// \brief Adds white Gaussian noise of the given one-sided power density.
///
/// The noise covers the whole simulated window: for a complex baseband signal
/// the added power is `density * fs`, for a real passband signal (0..fs/2)
/// it is `density * fs / 2`.
///
/// \param signal            Signal to which the noise is added (in place).
/// \param densityWattsPerHz One-sided noise power spectral density in W/Hz.
/// \param seed              Seed of the random generator (reproducible results).
void addThermalNoise(Signal& signal, double densityWattsPerHz, unsigned seed);

}  // namespace rf
