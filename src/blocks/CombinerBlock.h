#pragma once
/// \file CombinerBlock.h
/// \brief N-way power combiner.
/// \ingroup blocks
///
/// Adds its inputs. Each input is attenuated by 10 log N dB plus an excess
/// loss, so N equal uncorrelated signals give the power of one of them (the
/// classic 3 dB loss of a two-way combiner). All inputs must share sample
/// rate, centre frequency and representation.

#include "core/Block.h"

namespace rf {

/// \brief N-input power combiner (adds its inputs).
class CombinerBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("Combiner");
    explicit CombinerBlock(int id);

    Kind kind() const override { return Kind::Combiner; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    int inputCount() const override { return static_cast<int>(number("ways")); }
    std::vector<Signal> processPorts(const std::vector<const Signal*>& inputs, QStringList& log) const override;

protected:
    TwoPort modelTwoPort(double freqHz) const override;

private:
    double transmission() const;
};

}  // namespace rf
