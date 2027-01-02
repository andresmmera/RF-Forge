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
    /// Signals on the wires that end at a scope (see runSimulation()), keyed by Connection::id. The others are freed as soon as
    /// the blocks that need them have run: signals of some million samples would fill the memory.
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
///
/// Each source is generated in a window just wide enough for its signal. If the
/// circuit has a simulated bandwidth, sources whose signals can meet without a
/// frequency conversion share one window of at least that width, from 0 Hz up or
/// centred on them, and their thermal noise fills it. So the noise floor is
/// continuous between carriers, and there is out-of-band noise for an ADC to alias.
///
/// \param keepAllWires Keep the signal of every wire, not only of those that end at a scope.
SimulationResult runSimulation(const Circuit& circuit, bool keepAllWires = false);

}  // namespace rf
