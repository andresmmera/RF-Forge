#pragma once
/// \file AttenuatorBlock.h
/// Ideal, perfectly linear attenuator (flat loss, infinite intercept points).

#include "core/Block.h"

namespace rf {

/// \brief Matched flat attenuator (pad).
class AttenuatorBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("Attenuator");

    explicit AttenuatorBlock(int id);

    Kind kind() const override { return Kind::Attenuator; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    bool isPassive() const override { return true; }
    Signal process(const Signal* input, QStringList& log) const override;
    TwoPort modelTwoPort(double freqHz) const override;
    double noiseFigureDb(double centerFreqHz) const override;
};

}  // namespace rf
