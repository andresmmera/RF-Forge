#pragma once
/// \file CombinerBlock.h
/// \brief N-way power combiner.
/// \ingroup blocks
///
/// Adds its inputs. Each input is attenuated by 10 log N dB plus an excess
/// loss, so N equal uncorrelated signals give the power of one of them (the
/// classic 3 dB loss of a two-way combiner).
///
/// The inputs may come from different sources with different sample rates,
/// centre frequencies and lengths (e.g. several LTE carriers of a band): they
/// are resampled onto a common window that covers all of them (see
/// resampleAndShift()). Real and complex signals cannot be mixed.
///
/// If an input carries thermal noise, the output has the noise floor of a passive
/// part at 290 K over the whole common window (see addMissingNoise()).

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
    bool isPassive() const override { return true; }
    int inputCount() const override { return static_cast<int>(number("ways")); }
    std::vector<Signal> processPorts(const std::vector<const Signal*>& inputs, QStringList& log) const override;

protected:
    TwoPort modelTwoPort(double freqHz) const override;

private:
    double transmission() const;
    void addMissingNoise(Signal& out, const std::vector<const Signal*>& inputs) const;
};

}  // namespace rf
