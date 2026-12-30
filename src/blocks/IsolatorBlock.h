#pragma once
/// \file IsolatorBlock.h
/// \brief Isolator: small forward loss, large reverse isolation.
/// \ingroup blocks
///
/// A non-reciprocal two-port (ferrite device) that protects an amplifier from
/// load mismatch. In the time-domain run it is a plain loss; in the S-parameter
/// model S12 is the isolation.

#include "core/Block.h"

namespace rf {

/// \brief One-way device: low forward loss, high reverse isolation.
class IsolatorBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("Isolator");
    explicit IsolatorBlock(int id);

    Kind kind() const override { return Kind::Isolator; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    bool isPassive() const override { return true; }
    Signal process(const Signal* input, QStringList& log) const override;
    double noiseFigureDb(double centerFreqHz) const override;

protected:
    TwoPort modelTwoPort(double freqHz) const override;
};

}  // namespace rf
