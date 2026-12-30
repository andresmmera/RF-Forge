#pragma once
/// \file CouplerBlock.h
/// \brief Directional coupler: a through output and a weakly coupled output.
/// \ingroup blocks
///
/// Output 0 ("Through") carries almost all the power; output 1 ("Coupled")
/// carries `coupling` dB below the input. Used to sample a signal for
/// measurement (feedback loops, power detection) without disturbing it.

#include "core/Block.h"

namespace rf {

/// \brief Directional coupler with a through and a coupled output.
class CouplerBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("Coupler");
    explicit CouplerBlock(int id);

    Kind kind() const override { return Kind::Coupler; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    bool isPassive() const override { return true; }
    int outputCount() const override { return 2; }
    QString outputName(int index) const override { return index == 0 ? "Through" : "Coupled"; }
    std::vector<Signal> processPorts(const std::vector<const Signal*>& inputs, QStringList& log) const override;

protected:
    TwoPort modelTwoPort(double freqHz) const override { return modelTwoPortBetween(freqHz, 0, 0); }
    TwoPort modelTwoPortBetween(double freqHz, int inputPort, int outputPort) const override;

private:
    double coupledTransmission() const;
    double throughTransmission() const;
};

}  // namespace rf
