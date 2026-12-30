#include "core/Simulator.h"

#include <set>

namespace rf {

SimulationResult runSimulation(const Circuit& circuit) {
    SimulationResult result;
    if (circuit.level() == CellLevel::Circuit) {
        result.log << "A circuit-level cell has S-parameters only: use it in a system-level cell to see spectra.";
        return result;
    }
    std::map<std::pair<int, int>, Signal> outputs;  // (block id, output port) -> signal
    std::set<int> done;

    bool progress = true;
    while (progress) {
        progress = false;
        for (const auto& block : circuit.blocks()) {
            if (done.count(block->id())) continue;

            // Gather the inputs; wait until every connected one has a signal.
            std::vector<const Signal*> inputs(static_cast<std::size_t>(block->inputCount()), nullptr);
            bool ready = true, anyConnected = false;
            for (const Connection& c : circuit.connections()) {
                if (c.toBlock != block->id() || !c.isSignal()) continue;
                const auto it = outputs.find({c.fromBlock, c.fromPort});
                if (it == outputs.end()) { ready = false; break; }
                inputs[static_cast<std::size_t>(c.toPort)] = &it->second;
                anyConnected = true;
            }
            if (!ready || (block->hasInput() && !anyConnected)) continue;

            QStringList blockLog;
            try {
                std::vector<Signal> produced = block->run(inputs, blockLog);
                for (const QString& line : blockLog) result.log << block->name() + ": " + line;
                for (std::size_t port = 0; port < produced.size(); ++port) {
                    result.log << QString("%1: output %2 power %3 dBm")
                                      .arg(block->name(), block->outputName(static_cast<int>(port)))
                                      .arg(produced[port].averagePowerDbm(), 0, 'f', 2);
                    outputs[{block->id(), static_cast<int>(port)}] = std::move(produced[port]);
                }
                // Publish the signal on every wire leaving the block.
                for (const Connection& c : circuit.connections()) {
                    if (c.fromBlock == block->id() && c.isSignal()) {
                        const auto it = outputs.find({c.fromBlock, c.fromPort});
                        if (it != outputs.end()) result.connectionSignals[c.id] = it->second;
                    }
                }
            } catch (const std::exception& e) {
                result.log << QString("%1: ERROR - %2").arg(block->name(), e.what());
            }
            done.insert(block->id());
            progress = true;
        }
    }
    for (const auto& block : circuit.blocks()) {
        if (!done.count(block->id())) {
            result.log << block->name() + ": not fed by any source, skipped (time-domain run)";
        }
    }
    return result;
}

}  // namespace rf
