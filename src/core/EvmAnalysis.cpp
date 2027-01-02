#include "core/EvmAnalysis.h"

#include <set>

#include "blocks/ScopeBlock.h"
#include "blocks/SourceBlock.h"

namespace rf {

ScopeEvm measureScopeEvm(const Circuit& circuit, int scopeId, const Signal& signal) {
    ScopeEvm best;
    const auto* scope = dynamic_cast<const ScopeBlock*>(circuit.block(scopeId));
    if (!scope) return best;
    const QString waveform = scope->text("channelPreset");

    std::set<int> upstream = {scopeId};
    for (bool grown = true; grown;) {
        grown = false;
        for (const Connection& c : circuit.connections()) {
            if (c.isSignal() && upstream.count(c.toBlock) && upstream.insert(c.fromBlock).second) grown = true;
        }
    }
    const ChannelPlan plan = scope->channelPlan();
    const double channel = plan.absolutePosition ? plan.offsetHz : (signal.isReal ? 0.0 : signal.centerFreqHz) + plan.offsetHz;
    for (int id : upstream) {
        const auto* source = dynamic_cast<const SourceBlock*>(circuit.block(id));
        if (!source || !source->isOfdm() || source->text("preset") != waveform) continue;
        try {
            EvmResult r = measureEvm(signal, channel, source->ofdmConfig());
            if (best.valid && r.evm >= best.result.evm) continue;
            best.valid = true;
            best.sourceName = source->name();
            best.result = std::move(r);
        } catch (const std::exception& e) {
            if (!best.valid) best.message = QString("EVM: %1").arg(e.what());
        }
    }
    if (best.valid && best.result.evm > 0.7) {  // the data are not in this channel, or are lost in it
        best = {};
        best.message = "EVM: the data of the source were not recognized in this channel";
    } else if (best.valid) {
        best.message = QString("EVM %1 % (%2 dB), data of %3").arg(100.0 * best.result.evm, 0, 'f', 2).arg(best.result.evmDb(), 0, 'f', 1).arg(best.sourceName);
    } else if (best.message.isEmpty()) {
        best.message = "EVM: there is no " + waveform + " source before this scope";
    }
    return best;
}

}  // namespace rf
