#pragma once
/// \file DiplexerBlock.h
/// \brief Diplexer: splits a signal into a low-pass and a high-pass output.
/// \ingroup blocks
///
/// Output 0 ("Low") passes frequencies below the crossover, output 1 ("High")
/// the frequencies above it (Butterworth responses that cross at -3 dB).
/// Used to separate forward and return paths (CATV), or two bands (FDD).

#include "core/Block.h"

namespace rf {

/// \brief Diplexer: one input, low-band and high-band outputs.
class DiplexerBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("Diplexer");
    explicit DiplexerBlock(int id);

    Kind kind() const override { return Kind::Diplexer; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    bool isPassive() const override { return true; }
    int outputCount() const override { return 2; }
    QString outputName(int index) const override { return index == 0 ? "Low" : "High"; }
    std::vector<Signal> processPorts(const std::vector<const Signal*>& inputs, QStringList& log) const override;

protected:
    TwoPort modelTwoPort(double freqHz) const override { return modelTwoPortBetween(freqHz, 0, 0); }
    TwoPort modelTwoPortBetween(double freqHz, int inputPort, int outputPort) const override;

private:
    double powerResponse(double freqHz, int outputPort) const;
};

}  // namespace rf
