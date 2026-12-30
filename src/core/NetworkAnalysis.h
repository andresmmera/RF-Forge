#pragma once
/// \file NetworkAnalysis.h
/// \brief Small-signal S-parameter sweep of a device under test (DUT).
/// \ingroup core
///
/// For every Network Analyzer block in a circuit, the DUT is the path of blocks
/// wired between the analyzer's two ports. Either port can be at the input of the
/// DUT: S21 always goes from port 1 to port 2, and the sweep frequency is the one
/// at the input of the DUT. Branches
/// that leave the path are treated as matched terminations. Each block
/// contributes its Block::twoPortBetween() model (or its Touchstone file); the
/// path is cascaded including reflections between blocks, at every sweep
/// frequency. Mixers translate the frequency along the path.
///
/// In a circuit-level cell the circuit between its ports is solved instead (see
/// CircuitSolver), once for every S-Parameter Sweep block.

#include <vector>

#include <QStringList>

#include "core/Circuit.h"

namespace rf {

/// \brief The device between the two ports of an instrument: a chain of blocks in the direction of the signal.
struct DevicePath {
    struct Hop {
        const Block* block;
        int inPort;
        int outPort;
    };
    std::vector<Hop> hops;
    bool reversed = false;  ///< The signal enters the device from port 2 of the instrument.
    QString description() const;
};
/// \brief Finds the device wired to a network or noise figure analyzer. Throws std::runtime_error if there is none.
DevicePath findDevicePath(const Circuit& circuit, int instrumentId);

/// \brief S-parameters of one analyzer versus (input) frequency.
struct SParamSweep {
    int analyzerId = 0;
    QString analyzerName;
    std::vector<double> freqHz;
    int ports = 2;
    std::vector<std::vector<Complex>> data;  ///< [(row - 1) * ports + col - 1][point]

    /// S(row, col) versus frequency; ports are numbered from 1.
    const std::vector<Complex>& s(int row, int col) const { return data[static_cast<std::size_t>((row - 1) * ports + col - 1)]; }
    /// Appends one frequency; `matrix` is row-major.
    void append(double f, const std::vector<Complex>& matrix) {
        freqHz.push_back(f);
        data.resize(matrix.size());
        for (std::size_t i = 0; i < matrix.size(); ++i) data[i].push_back(matrix[i]);
    }
};

/// \brief Sweeps and log produced by runNetworkAnalysis().
struct NetworkAnalysisResult {
    std::vector<SParamSweep> sweeps;  ///< One per analyzer that could be evaluated.
    QStringList log;                  ///< Path descriptions, warnings, errors.
};

/// \brief Runs every Network Analyzer of the circuit. Never throws; problems go to the log.
NetworkAnalysisResult runNetworkAnalysis(const Circuit& circuit);

}  // namespace rf
