#pragma once
/// \file CascadeAnalysis.h
/// \brief Cascade (Friis) budget: gain, noise figure, intercept points along a signal path.
/// \ingroup core
///
/// For every Scope the chain of blocks from its Source is analysed:
///  * cumulative gain  G = G1 G2 ...
///  * cumulative noise factor (Friis)  F = F1 + (F2-1)/G1 + (F3-1)/(G1 G2) + ...
///  * cumulative output intercept / compression (linear power, output referred)
///        1/P = 1/P_k + 1/(P_prev * G_k)
/// Between a Quadrature Mixer and the I/Q Combiner the gains in the Friis formula count 3 dB more: both
/// sides of the LO share one real signal of half the bandwidth (StageSpec::noiseFoldingDb).
/// Every stage counts with the gain and noise figure between the ports that the signal uses; a passive one
/// has a noise figure equal to its loss (Block::measuredNoiseFigureDb).
/// The frequency is tracked through mixers, so every stage is evaluated at its own
/// input frequency.

#include <vector>

#include <QString>

#include "core/Circuit.h"

namespace rf {

/// \brief One row of the budget table.
struct CascadeStage {
    QString name;
    QString type;
    double frequencyHz = 0.0;        ///< Centre frequency at the stage input.
    StageSpec spec;                  ///< The stage on its own.
    double cumGainDb = 0.0;          ///< Cumulative gain up to and including this stage.
    double cumNoiseFigureDb = 0.0;
    double cumOip3Dbm = 0.0;         ///< Infinity while all stages so far are linear.
    double cumOp1dBDbm = 0.0;
};

/// \brief Budget of the path from a Source to one Scope.
struct CascadeResult {
    int scopeId = 0;
    QString scopeName;
    QString sourceName;
    std::vector<CascadeStage> stages;
    double inputNoiseDbmPerHz = 0.0;  ///< Total noise referred to the input: -174 dBm/Hz + NF.
};

/// \brief One result per Scope that is fed by a Source. Stages without a model are skipped.
std::vector<CascadeResult> analyzeCascades(const Circuit& circuit);

}  // namespace rf
