#pragma once
/// \file AntennaBlock.h
/// \brief Antenna with a gain in dBi; a transmit antenna raises the radiated
/// power (EIRP = P + G), a receive antenna raises the captured power.
/// \ingroup blocks
///
/// The same block serves both ends of a link. Extra pointing / polarization
/// loss is subtracted from the gain. The return loss is used by the network
/// analyzer only.
///
/// **Noise.** With thermal noise enabled, the antenna adds the noise it picks up
/// from its surroundings: k * T_ant * B at its terminals (T_ant = 290 K by
/// default; a dish looking at the cold sky has less). This noise does *not*
/// scale with the antenna gain, which is why a high-gain receive antenna
/// improves the SNR.

#include "core/Block.h"

namespace rf {

/// \brief Antenna with gain, return loss and noise temperature.
class AntennaBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("Antenna");
    explicit AntennaBlock(int id);

    Kind kind() const override { return Kind::Antenna; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    Signal process(const Signal* input, QStringList& log) const override;
    double noiseFigureDb(double centerFreqHz) const override;

protected:
    TwoPort modelTwoPort(double freqHz) const override;

private:
    double effectiveGainDb() const;
};

}  // namespace rf
