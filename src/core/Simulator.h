#pragma once
/// \file Simulator.h
/// \brief Time-domain simulation: propagates signals from every source through the circuit.
/// \ingroup core

#include <map>

#include <QStringList>

#include "core/Circuit.h"

namespace rf {

/// \brief Output of runSimulation().
struct SimulationResult {
    /// Signal travelling on each wire, keyed by Connection::id.
    std::map<int, Signal> connectionSignals;
    /// Human readable trace: per-block output power, warnings, errors.
    QStringList log;
};

/// \brief Runs the whole circuit.
///
/// A block is executed as soon as every connected input has a signal, so
/// splitters, combiners and any other multi-port topology are handled. Never
/// throws: block errors are reported in the log and the affected branch simply
/// produces no signal.
SimulationResult runSimulation(const Circuit& circuit);

}  // namespace rf
