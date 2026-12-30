#include "core/CascadeAnalysis.h"

#include <cmath>

#include "dsp/Noise.h"

namespace rf {
namespace {

const Connection* firstIncoming(const Circuit& c, int blockId) {
    for (const Connection& w : c.connections()) {
        if (w.toBlock == blockId && w.isSignal()) return &w;
    }
    return nullptr;
}

double mwFromDbm(double dbm) { return std::pow(10.0, dbm / 10.0); }
double dbmFromMw(double mw) { return 10.0 * std::log10(mw); }

}  // namespace

std::vector<CascadeResult> analyzeCascades(const Circuit& circuit) {
    std::vector<CascadeResult> results;
    for (const auto& scope : circuit.blocks()) {
        if (scope->kind() != Block::Kind::Scope) continue;

        // Walk backwards (every input has one wire) until a source is reached.
        std::vector<const Block*> chain;  // scope's predecessors, nearest first
        const Block* current = scope.get();
        const Block* source = nullptr;
        for (std::size_t guard = 0; guard <= circuit.blocks().size(); ++guard) {
            const Connection* wire = firstIncoming(circuit, current->id());
            if (!wire) break;
            current = circuit.block(wire->fromBlock);
            if (current->kind() == Block::Kind::Source) { source = current; break; }
            chain.push_back(current);
        }
        if (!source) continue;

        CascadeResult r;
        r.scopeName = scope->name();
        r.sourceName = source->name();

        double f = source->number("centerMHz") * 1e6;
        double gainLin = 1.0, noiseGain = 1.0, factor = 1.0;
        double oip3Inv = 0.0, p1Inv = 0.0;  // 1/P in 1/mW, output referred
        for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
            const Block* b = *it;
            CascadeStage s;
            s.name = b->name();
            s.type = b->typeName();
            s.frequencyHz = f;
            try {
                s.spec = b->stageSpec(f);
            } catch (const std::exception&) {
                f = b->translatedFrequency(f);
                continue;  // no model: skip the stage
            }
            const double g = dbToPowerRatio(s.spec.gainDb);
            factor += (dbToPowerRatio(s.spec.noiseFigureDb) - 1.0) / noiseGain;  // Friis, uses gain *before* this stage
            // Output-referred intercepts: earlier stages are amplified by g.
            oip3Inv = oip3Inv / g + (std::isfinite(s.spec.oip3Dbm) ? 1.0 / mwFromDbm(s.spec.oip3Dbm) : 0.0);
            p1Inv = p1Inv / g + (std::isfinite(s.spec.op1dBDbm) ? 1.0 / mwFromDbm(s.spec.op1dBDbm) : 0.0);
            gainLin *= g;
            noiseGain *= g * dbToPowerRatio(s.spec.noiseFoldingDb);

            s.cumGainDb = 10.0 * std::log10(gainLin);
            s.cumNoiseFigureDb = 10.0 * std::log10(factor);
            const double inf = std::numeric_limits<double>::infinity();
            s.cumOip3Dbm = oip3Inv > 0.0 ? dbmFromMw(1.0 / oip3Inv) : inf;
            s.cumOp1dBDbm = p1Inv > 0.0 ? dbmFromMw(1.0 / p1Inv) : inf;
            r.stages.push_back(s);
            f = b->translatedFrequency(f);
        }
        r.inputNoiseDbmPerHz = wattsToDbm(kT0) + (r.stages.empty() ? 0.0 : r.stages.back().cumNoiseFigureDb);
        results.push_back(std::move(r));
    }
    return results;
}

}  // namespace rf
