#include "core/NetworkAnalysis.h"

#include <set>
#include <stdexcept>

#include "core/CircuitSolver.h"

namespace rf {
namespace {

struct Hop {
    const Block* block;
    int inPort;
    int outPort;
};

/// Depth-first search for a path from the analyzer's output 0 back to its input 0.
bool searchPath(const Circuit& circuit, const Block& analyzer, int blockId, int outPort,
                std::set<int>& visited, std::vector<Hop>& path) {
    for (const Connection& c : circuit.connections()) {
        if (c.fromBlock != blockId || c.fromPort != outPort) continue;
        if (c.toBlock == analyzer.id()) {
            if (c.toPort == 0) return true;  // reached port 2
            continue;
        }
        const Block* next = circuit.block(c.toBlock);
        if (next->kind() == Block::Kind::Analyzer || visited.count(next->id())) continue;
        visited.insert(next->id());
        for (int out = 0; out < next->outputCount(); ++out) {
            path.push_back({next, c.toPort, out});
            if (searchPath(circuit, analyzer, next->id(), out, visited, path)) return true;
            path.pop_back();
        }
        visited.erase(next->id());
    }
    return false;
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

NetworkAnalysisResult runNetworkAnalysis(const Circuit& circuit) {
    if (circuit.level() == CellLevel::Circuit) return sweepCircuit(circuit);
    NetworkAnalysisResult result;
    bool anyAnalyzer = false;

    for (const auto& analyzer : circuit.blocks()) {
        if (analyzer->kind() != Block::Kind::Analyzer) continue;
        anyAnalyzer = true;

        std::vector<Hop> path;
        std::set<int> visited;
        if (!searchPath(circuit, *analyzer, analyzer->id(), 0, visited, path)) {
            result.log << analyzer->name() + ": no path from port 1 (output) to port 2 (input)";
            continue;
        }
        QStringList names;
        for (const Hop& h : path) names << h.block->name();
        result.log << analyzer->name() + ": DUT = " + (names.isEmpty() ? "(direct connection)" : names.join(" → "));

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
                for (const Hop& h : path) {
                    total = cascade(total, h.block->twoPortBetween(f, h.inPort, h.outPort));
                    f = h.block->translatedFrequency(f);
                }
                sweep.append(f0, {total.s11, total.s12, total.s21, total.s22});
            }
        } catch (const std::exception& e) {
            result.log << analyzer->name() + ": ERROR - " + e.what();
            continue;
        }
        result.sweeps.push_back(std::move(sweep));
    }
    if (!anyAnalyzer) result.log << "No Network Analyzer block in this cell.";
    return result;
}

}  // namespace rf
