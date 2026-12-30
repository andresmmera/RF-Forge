#pragma once
/// \file NoiseAnalysis.h
/// \brief Noise figure and gain versus frequency of a device under test.
/// \ingroup core
///
/// For every Noise Figure Analyzer the device is the path of blocks wired between its
/// two ports (findDevicePath). At each frequency the noise factors are cascaded with the
/// Friis formula, F = F1 + (F2 - 1)/G1 + (F3 - 1)/(G1 G2) + ..., where F and G of every
/// block are those at the frequency at its input (mixers translate it). This is the
/// result of a Y-factor measurement whose receiver adds no noise of its own.
///
/// As in the cascade budget the stages are matched, and a mixer adds no noise from its
/// image band.

#include <vector>

#include <QString>
#include <QStringList>

#include "core/Circuit.h"

namespace rf {

/// \brief Result of one analyzer versus the frequency at the input of the device.
struct NoiseSweep {
    int analyzerId = 0;
    QString analyzerName;
    std::vector<double> freqHz;
    std::vector<double> noiseFigureDb;
    std::vector<double> gainDb;
};

/// Equivalent input noise temperature in kelvin, 290 K (F - 1).
double noiseTemperatureK(double noiseFigureDb);

/// \brief Sweeps and log produced by runNoiseAnalysis().
struct NoiseAnalysisResult {
    std::vector<NoiseSweep> sweeps;  ///< One per analyzer that could be evaluated.
    QStringList log;                 ///< Path descriptions, notes, errors.
};

/// \brief Runs every Noise Figure Analyzer of the circuit. Never throws; problems go to the log.
NoiseAnalysisResult runNoiseAnalysis(const Circuit& circuit);

}  // namespace rf
