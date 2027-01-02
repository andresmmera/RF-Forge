#include "core/ParameterSweep.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>

#include "blocks/ScopeBlock.h"
#include "core/CascadeAnalysis.h"
#include "core/EvmAnalysis.h"
#include "core/Simulator.h"
#include "dsp/ChannelMeasurement.h"

namespace rf {
namespace {

const Parameter& numberParameter(const Circuit& circuit, const SweepSetup& setup) {
    if (const Block* block = circuit.block(setup.blockId)) {
        for (const Parameter& p : block->parameters()) {
            if (p.key == setup.parameter && p.type == Parameter::Type::Number) return p;
        }
    }
    throw std::runtime_error("choose a block and a parameter");
}

}  // namespace

const std::vector<SweepQuantityInfo>& sweepQuantities() {
    static const std::vector<SweepQuantityInfo> list = {
        {SweepQuantity::Power, "power", "Total power", "dBm"},
        {SweepQuantity::ChannelPower, "channel", "Channel power", "dBm"},
        {SweepQuantity::Aclr, "aclr", "ACLR (worst adjacent channel)", "dB"},
        {SweepQuantity::Evm, "evm", "EVM", "%"},
        {SweepQuantity::Gain, "gain", "Gain (Cascade)", "dB"},
        {SweepQuantity::NoiseFigure, "nf", "Noise figure (Cascade)", "dB"},
        {SweepQuantity::Oip3, "oip3", "OIP3 (Cascade)", "dBm"},
    };
    return list;
}

std::vector<double> sweepValues(const Circuit& circuit, const SweepSetup& setup) {
    const Parameter& p = numberParameter(circuit, setup);
    if (setup.start == setup.stop || setup.points < 2) throw std::runtime_error("the range is empty");
    const double low = std::clamp(std::min(setup.start, setup.stop), p.minimum, p.maximum);
    const double high = std::clamp(std::max(setup.start, setup.stop), p.minimum, p.maximum);
    if (low >= high) throw std::runtime_error("the range is outside the limits of the parameter");
    double step = (high - low) / (setup.points - 1);
    if (p.decimals == 0) step = std::max(1.0, std::round(step));
    std::vector<double> values;
    for (int i = 0; i < setup.points && low + i * step <= high * (1.0 + (high > 0 ? 1e-12 : -1e-12)) + 1e-12; ++i) {
        const double v = low + i * step;
        values.push_back(p.decimals == 0 ? std::round(v) : v);
    }
    return values;
}

SweepResult runParameterSweep(const Circuit& original, const SweepSetup& setup, std::size_t fftSize, const std::function<bool(int)>& progress) {
    const std::vector<double> values = sweepValues(original, setup);
    const std::unique_ptr<Circuit> circuit = original.clone();
    Block* block = circuit->block(setup.blockId);

    SweepResult result;
    std::map<std::pair<int, SweepQuantity>, SweepCurve> curves;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (progress && !progress(static_cast<int>(i))) {
            result.cancelled = true;
            break;
        }
        block->setParameter(setup.parameter, values[i]);
        circuit->pruneConnections();  // the parameter may be a number of ports
        auto add = [&](const Block& scope, SweepQuantity quantity, double y) {
            if (!std::isfinite(y)) return;
            SweepCurve& c = curves[{scope.id(), quantity}];
            c.quantity = quantity;
            c.scopeId = scope.id();
            c.scopeName = scope.name();
            c.x.push_back(values[i]);
            c.y.push_back(y);
        };

        const SimulationResult simulation = runSimulation(*circuit);
        for (const QString& line : simulation.log) {
            if (line.contains("ERROR") && !result.log.contains(line)) result.log << line;
        }
        for (const Connection& wire : circuit->connections()) {
            const auto* scope = dynamic_cast<const ScopeBlock*>(circuit->block(wire.toBlock));
            const auto it = simulation.connectionSignals.find(wire.id);
            if (!scope || it == simulation.connectionSignals.end()) continue;
            const Signal& signal = it->second;
            add(*scope, SweepQuantity::Power, signal.averagePowerDbm());
            const ChannelPlan plan = scope->channelPlan();
            if (!plan.enabled) continue;
            double aclr = std::numeric_limits<double>::infinity();
            for (const ChannelResult& c : measureChannels(computeSpectrum(signal, fftSize), plan).channels) {
                if (c.isMain) add(*scope, SweepQuantity::ChannelPower, c.powerDbm);
                else if (c.inSpan) aclr = std::min(aclr, c.aclrDb);
            }
            add(*scope, SweepQuantity::Aclr, aclr);
            if (!scope->measuresEvm()) continue;
            if (const ScopeEvm evm = measureScopeEvm(*circuit, scope->id(), signal); evm.valid) add(*scope, SweepQuantity::Evm, 100.0 * evm.result.evm);
        }
        for (const CascadeResult& cascade : analyzeCascades(*circuit)) {
            if (cascade.stages.empty()) continue;
            const Block* scope = circuit->block(cascade.scopeId);
            add(*scope, SweepQuantity::Gain, cascade.stages.back().cumGainDb);
            add(*scope, SweepQuantity::NoiseFigure, cascade.stages.back().cumNoiseFigureDb);
            add(*scope, SweepQuantity::Oip3, cascade.stages.back().cumOip3Dbm);
        }
    }
    for (auto& [key, curve] : curves) result.curves.push_back(std::move(curve));
    return result;
}

}  // namespace rf
