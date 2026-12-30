#pragma once
/// \file NoiseFigureAnalyzerBlock.h
/// Noise figure analyzer: a calibrated noise source and a receiver. The device under
/// test is the chain of blocks between its two ports, as for the network analyzer:
/// each port can be wired to the input or to the output of the chain. The noise
/// source is always the port at the input.
///
/// The block holds the sweep settings only; the measurement is done by
/// runNoiseAnalysis() (core/NoiseAnalysis.h). It plays no part in the time-domain
/// simulation.

#include "core/Block.h"

namespace rf {

/// \brief Noise figure analyzer: sweep settings for runNoiseAnalysis().
class NoiseFigureAnalyzerBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("Noise Figure Analyzer");

    explicit NoiseFigureAnalyzerBlock(int id);

    Kind kind() const override { return Kind::NoiseAnalyzer; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    QString inputName(int) const override { return QStringLiteral("Port 2"); }
    QString outputName(int) const override { return QStringLiteral("Port 1"); }
    Signal process(const Signal* input, QStringList& log) const override;
};

}  // namespace rf
