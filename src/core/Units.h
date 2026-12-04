#pragma once
/// \file Units.h
/// Small helpers for dB / dBm / Watt conversions.
///
/// Conventions used across the whole project:
///  * Power is in Watts internally, dBm only at the user interface.
///  * Complex baseband samples are "power normalised": |x|^2 is the
///    instantaneous power in Watts (so mean(|x|^2) is the average power).
///  * Frequencies are in Hz internally, MHz in the user interface.

#include <algorithm>
#include <cmath>

namespace rf {

constexpr double kPi = 3.14159265358979323846;

/// Converts dB to a power ratio.
inline double dbToPowerRatio(double db) { return std::pow(10.0, db / 10.0); }
/// Converts dB to an amplitude ratio (20 log10 convention).
inline double dbToAmplitudeRatio(double db) { return std::pow(10.0, db / 20.0); }
/// Converts dBm to watts.
inline double dbmToWatts(double dbm) { return 1e-3 * dbToPowerRatio(dbm); }

/// Converts Watts to dBm. Clamped so log10(0) never occurs.
inline double wattsToDbm(double watts) {
    return 10.0 * std::log10(std::max(watts, 1e-33) / 1e-3);
}

}  // namespace rf
