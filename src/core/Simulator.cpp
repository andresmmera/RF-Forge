#include "core/Simulator.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <set>
#include <stdexcept>

#include "blocks/SourceBlock.h"
#include "dsp/Resample.h"

namespace rf {

namespace {

/// The sources in groups whose signals can meet without passing a mixer or an ADC.
std::vector<std::vector<const SourceBlock*>> sourceGroups(const Circuit& circuit) {
    // Each block has an input side (2i) and an output side (2i + 1); sides at the same frequency are united.
    const auto& blocks = circuit.blocks();
    std::vector<std::size_t> parent(2 * blocks.size());
    std::iota(parent.begin(), parent.end(), std::size_t{0});
    auto root = [&](std::size_t i) {
        while (parent[i] != i) i = parent[i];
        return i;
    };
    auto unite = [&](std::size_t a, std::size_t b) { parent[root(a)] = root(b); };
    std::map<int, std::size_t> indexOf;
    for (std::size_t i = 0; i < blocks.size(); ++i) {
        indexOf[blocks[i]->id()] = i;
        const Block::Kind kind = blocks[i]->kind();
        if (kind != Block::Kind::Mixer && kind != Block::Kind::QuadratureMixer && kind != Block::Kind::Adc) unite(2 * i, 2 * i + 1);
    }
    for (const Connection& c : circuit.connections()) {
        if (c.isSignal()) unite(2 * indexOf[c.fromBlock] + 1, 2 * indexOf[c.toBlock]);
    }
    std::map<std::size_t, std::vector<const SourceBlock*>> groups;
    for (std::size_t i = 0; i < blocks.size(); ++i) {
        if (const auto* source = dynamic_cast<const SourceBlock*>(blocks[i].get())) groups[root(2 * i)].push_back(source);
    }
    std::vector<std::vector<const SourceBlock*>> result;
    for (auto& [key, group] : groups) result.push_back(std::move(group));
    return result;
}

/// Generates the sources of a group in one window of at least `bandwidth`. Throws if that is too large.
std::map<int, Signal> generateInCommonWindow(const std::vector<const SourceBlock*>& group, double bandwidth, QStringList& log) {
    std::map<int, Signal> windowed;
    double low = 0.0, high = 0.0;
    bool real = false;
    for (const SourceBlock* source : group) {
        Signal s = source->waveform();
        const double lo = s.isReal ? 0.0 : s.centerFreqHz - s.sampleRateHz / 2.0;
        const double hi = s.isReal ? s.sampleRateHz / 2.0 : s.centerFreqHz + s.sampleRateHz / 2.0;
        low = windowed.empty() ? lo : std::min(low, lo);
        high = windowed.empty() ? hi : std::max(high, hi);
        real = real || s.isReal;
        windowed[source->id()] = std::move(s);
    }
    const double width = std::max(bandwidth, high - low);
    double center = 0.5 * (low + high);
    if (low >= 0.0) center = std::max(center, width / 2.0);  // there is nothing below 0 Hz
    for (const SourceBlock* source : group) {
        Signal& s = windowed[source->id()];
        const double rate = s.isReal ? 2.0 * width : width;
        const double length = std::floor(static_cast<double>(s.samples.size()) * rate / s.sampleRateHz);
        if (length > 16e6) throw std::runtime_error("the simulated bandwidth is too large for a signal of this length; reduce one of them");
        if (rate > s.sampleRateHz || (!s.isReal && center != s.centerFreqHz)) s = resampleAndShift(s, rate, center, static_cast<std::size_t>(length));
        source->addSourceNoise(s);
    }
    const double start = real ? 0.0 : center - width / 2.0;
    log << QString("Simulated band: %1 - %2 MHz%3").arg(start / 1e6, 0, 'f', 1).arg((start + width) / 1e6, 0, 'f', 1)
               .arg(width > bandwidth ? " (widened to hold all the sources)" : "");
    return windowed;
}

}  // namespace

SimulationResult runSimulation(const Circuit& circuit, bool keepAllWires) {
    SimulationResult result;
    if (circuit.level() == CellLevel::Circuit) {
        result.log << "A circuit-level cell has S-parameters only: use it in a system-level cell to see spectra.";
        return result;
    }
    std::map<std::pair<int, int>, Signal> outputs;  // (block id, output port) -> signal
    std::set<int> done;

    std::map<int, Signal> generated;  // sources already generated in a common window
    if (circuit.simulatedBandwidthHz() > 0.0) {
        for (const auto& group : sourceGroups(circuit)) {
            try {
                generated.merge(generateInCommonWindow(group, circuit.simulatedBandwidthHz(), result.log));
            } catch (const std::exception& e) {
                for (const SourceBlock* source : group) {
                    done.insert(source->id());
                    result.log << QString("%1: ERROR - %2").arg(source->name(), e.what());
                }
            }
        }
    }

    std::map<std::pair<int, int>, int> readers;  // wires from an output whose block has not run yet
    for (const Connection& c : circuit.connections()) {
        if (c.isSignal()) ++readers[{c.fromBlock, c.fromPort}];
    }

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
                std::vector<Signal> produced;
                if (const auto it = generated.find(block->id()); it != generated.end()) produced.push_back(std::move(it->second));
                else produced = block->run(inputs, blockLog);
                for (const QString& line : blockLog) result.log << block->name() + ": " + line;
                for (std::size_t port = 0; port < produced.size(); ++port) {
                    result.log << QString("%1: output %2 power %3 dBm")
                                      .arg(block->name(), block->outputName(static_cast<int>(port)))
                                      .arg(produced[port].averagePowerDbm(), 0, 'f', 2);
                    if (readers.count({block->id(), static_cast<int>(port)})) outputs[{block->id(), static_cast<int>(port)}] = std::move(produced[port]);
                }
                // Keep the signals that the user looks at.
                for (const Connection& c : circuit.connections()) {
                    if (c.fromBlock == block->id() && c.isSignal() && (keepAllWires || circuit.block(c.toBlock)->kind() == Block::Kind::Scope)) {
                        const auto it = outputs.find({c.fromBlock, c.fromPort});
                        if (it != outputs.end()) result.connectionSignals[c.id] = it->second;
                    }
                }
            } catch (const std::exception& e) {
                result.log << QString("%1: ERROR - %2").arg(block->name(), e.what());
            }
            for (const Connection& c : circuit.connections()) {
                if (c.toBlock != block->id() || !c.isSignal()) continue;
                if (--readers[{c.fromBlock, c.fromPort}] == 0) outputs.erase({c.fromBlock, c.fromPort});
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
