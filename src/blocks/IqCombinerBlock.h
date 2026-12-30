#pragma once
/// \file IqCombinerBlock.h
/// \brief Reads two real signals as one complex signal, z = (I + jQ) / sqrt(2).
/// \ingroup blocks
///
/// This is the first step of the digital part of an I/Q receiver, not an RF component. After a Quadrature
/// Mixer it restores the complex envelope of the RF signal around the LO: positive frequencies are above the
/// LO, negative ones below. The factor 1/sqrt(2) keeps the power equal to the power of I (or of Q).

#include "core/Block.h"

namespace rf {

/// \brief I and Q in, complex baseband out.
class IqCombinerBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("I/Q Combiner");
    explicit IqCombinerBlock(int id);

    Kind kind() const override { return Kind::IqCombiner; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    int inputCount() const override { return 2; }
    QString inputName(int index) const override { return index == 0 ? "I" : "Q"; }
    QString outputName(int) const override { return "I + jQ"; }
    bool acceptsSParameterFile() const override { return false; }  // arithmetic, not a component
    std::vector<Signal> processPorts(const std::vector<const Signal*>& inputs, QStringList& log) const override;
    StageSpec stageSpec(double centerFreqHz) const override;

protected:
    /// One path; the other one is assumed to be equal.
    TwoPort modelTwoPort(double) const override { return TwoPort::thru(); }
};

}  // namespace rf
