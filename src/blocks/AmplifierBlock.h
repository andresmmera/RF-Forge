#pragma once
/// \file AmplifierBlock.h
/// Nonlinear amplifier with gain, OP1dB, OIP3 and OIP2 (see AmplifierModel.h).

#include "core/Block.h"

namespace rf {

/// \brief Nonlinear amplifier: gain, noise figure, OP1dB, OIP3, OIP2 (see AmplifierModel).
class AmplifierBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("Amplifier");

    explicit AmplifierBlock(int id);

    Kind kind() const override { return Kind::Amplifier; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    Signal process(const Signal* input, QStringList& log) const override;
    TwoPort modelTwoPort(double freqHz) const override;
    double noiseFigureDb(double centerFreqHz) const override;
    StageSpec stageSpec(double centerFreqHz) const override;

protected:
    /// The amplifier is nonlinear: a Touchstone file shapes its gain, the model keeps the compression.
    bool handlesSParameterFile() const override { return true; }
};

}  // namespace rf
