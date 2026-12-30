#include "core/NetworkAnalysis.h"

#include <algorithm>
#include <set>
#include <stdexcept>

#include "core/CircuitSolver.h"

namespace rf {
namespace {

using Hop = DevicePath::Hop;

/// Whether a wire joins the two pins.
bool areJoined(const Circuit& circuit, const Pin& a, const Pin& b) {
    for (const Connection& c : circuit.connections()) {
        if ((c.start() == a && c.end() == b) || (c.start() == b && c.end() == a)) return true;
    }
    return false;
}

bool searchPath(const Circuit& circuit, const Pin& goal, const Pin& input, std::set<int>& visited, std::vector<Hop>& path);

/// Continues a path at an output: it ends there if the output is wired to `goal`.
bool searchFrom(const Circuit& circuit, const Pin& goal, const Pin& output, std::set<int>& visited, std::vector<Hop>& path) {
    if (areJoined(circuit, output, goal)) return true;
    for (const Connection& c : circuit.connections()) {
        if (c.isSignal() && c.start() == output && searchPath(circuit, goal, c.end(), visited, path)) return true;
    }
    return false;
}

/// Depth-first search for a path that enters a block at `input` and ends at an output wired to `goal`.
bool searchPath(const Circuit& circuit, const Pin& goal, const Pin& input, std::set<int>& visited, std::vector<Hop>& path) {
    const Block* block = circuit.block(input.block);
    if (block->isTwoPortInstrument() || !visited.insert(block->id()).second) return false;
    for (int out = 0; out < block->outputCount(); ++out) {
        path.push_back({block, input.index, out});
        if (searchFrom(circuit, goal, {block->id(), true, out}, visited, path)) return true;
        path.pop_back();
    }
    visited.erase(block->id());
    return false;
}

/// Path that enters the device from the analyzer port `start` and leaves it at the port `goal`; empty if there is none.
std::vector<Hop> findPath(const Circuit& circuit, const Pin& start, const Pin& goal) {
    std::vector<Hop> path;
    std::set<int> visited;
    for (const Connection& c : circuit.connections()) {
        if (!(c.start() == start) && !(c.end() == start)) continue;
        const Pin other = c.start() == start ? c.end() : c.start();
        if (!other.isOutput && searchPath(circuit, goal, other, visited, path)) break;
    }
    return path;
}

NetworkAnalysisResult sweepCircuit(const Circuit& circuit) {
    NetworkAnalysisResult result;
    bool anySweep = false;
    for (const auto& settings : circuit.blocks()) {
        if (settings->kind() != Block::Kind::Analyzer) continue;
        anySweep = true;
        const double start = settings->number("startMHz") * 1e6, stop = settings->number("stopMHz") * 1e6;
        const int points = static_cast<int>(settings->number("points"));
        try {
            if (stop <= start) throw std::runtime_error("stop frequency must be above start frequency");
            const CircuitSolver solver(circuit);
            SParamSweep sweep;
            sweep.analyzerId = settings->id();
            sweep.analyzerName = settings->name();
            sweep.ports = solver.portCount();
            for (int i = 0; i < points; ++i) {
                const double f = start + (stop - start) * i / (points - 1);
                sweep.append(f, solver.solve(f));
            }
            result.log << QString("%1: %2 port(s), %3 points").arg(settings->name()).arg(sweep.ports).arg(points);
            result.sweeps.push_back(std::move(sweep));
        } catch (const std::exception& e) {
            result.log << settings->name() + ": ERROR - " + QString::fromUtf8(e.what());
        }
    }
    if (!anySweep) result.log << "No S-Parameter Sweep block in this cell.";
    return result;
}

}  // namespace

QString DevicePath::description() const {
    QStringList names;
    for (const Hop& h : hops) names << h.block->name();
    return names.join(" → ") + (reversed ? " (port 2 at the input, port 1 at the output)" : "");
}

DevicePath findDevicePath(const Circuit& circuit, int instrumentId) {
    const Pin port1{instrumentId, true, 0}, port2{instrumentId, false, 0};
    DevicePath path;
    path.hops = findPath(circuit, port1, port2);
    path.reversed = path.hops.empty();
    if (path.reversed) path.hops = findPath(circuit, port2, port1);
    if (path.hops.empty()) throw std::runtime_error("no path between its ports; wire one to an input and the other to an output of the device");
    return path;
}

NetworkAnalysisResult runNetworkAnalysis(const Circuit& circuit) {
    if (circuit.level() == CellLevel::Circuit) return sweepCircuit(circuit);
    NetworkAnalysisResult result;
    bool anyAnalyzer = false;

    for (const auto& analyzer : circuit.blocks()) {
        if (analyzer->kind() != Block::Kind::Analyzer) continue;
        anyAnalyzer = true;

        DevicePath path;
        try {
            path = findDevicePath(circuit, analyzer->id());
        } catch (const std::exception& error) {
            result.log << analyzer->name() + ": " + error.what();
            continue;
        }
        result.log << analyzer->name() + ": DUT = " + path.description();

        const double start = analyzer->number("startMHz") * 1e6;
        const double stop = analyzer->number("stopMHz") * 1e6;
        const int points = static_cast<int>(analyzer->number("points"));
        if (stop <= start) {
            result.log << analyzer->name() + ": stop frequency must be above start frequency";
            continue;
        }

        SParamSweep sweep;
        sweep.analyzerId = analyzer->id();
        sweep.analyzerName = analyzer->name();
        try {
            for (int i = 0; i < points; ++i) {
                const double f0 = start + (stop - start) * i / (points - 1);
                double f = f0;  // frequency at the input of the current block
                TwoPort total = TwoPort::thru();
                for (const Hop& h : path.hops) {
                    total = cascade(total, h.block->twoPortBetween(f, h.inPort, h.outPort));
                    f = h.block->translatedFrequency(f);
                }
                if (path.reversed) sweep.append(f0, {total.s22, total.s21, total.s12, total.s11});
                else sweep.append(f0, {total.s11, total.s12, total.s21, total.s22});
            }
        } catch (const std::exception& e) {
            result.log << analyzer->name() + ": ERROR - " + e.what();
            continue;
        }
        result.sweeps.push_back(std::move(sweep));
    }
    const bool otherInstrument = std::any_of(circuit.blocks().begin(), circuit.blocks().end(), [](const auto& b) { return b->isTwoPortInstrument(); });
    if (!anyAnalyzer && !otherInstrument) result.log << "No Network Analyzer block in this cell.";
    return result;
}

}  // namespace rf
