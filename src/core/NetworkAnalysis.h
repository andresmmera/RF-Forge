#pragma once
/// \file NetworkAnalysis.h
/// \brief Small-signal S-parameter sweep of a device under test (DUT).
/// \ingroup core
///
/// For every Network Analyzer block in a circuit, the DUT is the path of blocks
/// wired from the analyzer's output (port 1) to its input (port 2). Branches
/// that leave the path are treated as matched terminations. Each block
/// contributes its Block::twoPortBetween() model (or its Touchstone file); the
/// path is cascaded including reflections between blocks, at every sweep
/// frequency. Mixers translate the frequency along the path.

#include <vector>

#include <QStringList>

#include "core/Circuit.h"

namespace rf {

/// \brief S-parameters of one analyzer versus (input) frequency.
struct SParamSweep {
    int analyzerId = 0;
    QString analyzerName;
    std::vector<double> freqHz;
    std::vector<Complex> s11, s21, s12, s22;
};

/// \brief Sweeps and log produced by runNetworkAnalysis().
struct NetworkAnalysisResult {
    std::vector<SParamSweep> sweeps;  ///< One per analyzer that could be evaluated.
    QStringList log;                  ///< Path descriptions, warnings, errors.
};

/// \brief Runs every Network Analyzer of the circuit. Never throws; problems go to the log.
NetworkAnalysisResult runNetworkAnalysis(const Circuit& circuit);

}  // namespace rf
