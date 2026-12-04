#pragma once
/// \file PathLossBlock.h
/// \brief Radio channel: path loss between two antennas, with several models.
/// \ingroup blocks
///
/// | Model | Valid for |
/// |-------|-----------|
/// | Free space (Friis) | line of sight, any frequency |
/// | Two-ray ground | line of sight over flat ground, beyond the crossover distance |
/// | Log-distance | measured exponent n and reference distance |
/// | Okumura-Hata | 150-1500 MHz, 1-20 km, macro cells |
/// | COST 231-Hata | 1500-2000 MHz, 1-20 km |
/// | 3GPP TR 38.901 UMa / UMi / InH | 0.5-100 GHz urban macro, urban micro, indoor office; LOS or NLOS |
///
/// The loss is evaluated at the *absolute frequency of every spectral bin*, so
/// a wideband signal sees the tilt of the channel. In the time-domain run the
/// block is a pure attenuator: it does not add noise. The noise floor of a
/// receiver comes from the receive Antenna block (k * T_ant * B at its terminals).
/// For the cascade (Friis) table the path counts as a lossy element, NF = loss.

#include "core/Block.h"

namespace rf {

/// \brief Radio channel with selectable path-loss model.
class PathLossBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("Path Loss");
    explicit PathLossBlock(int id);

    Kind kind() const override { return Kind::PathLoss; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    Signal process(const Signal* input, QStringList& log) const override;
    bool isParameterVisible(const QString& key) const override;
    double noiseFigureDb(double centerFreqHz) const override;
    double injectedNoiseFigureDb(double) const override { return 0.0; }

    /// \brief Path loss in dB at an absolute frequency, including the extra loss.
    double lossDbAt(double freqHz) const;
    /// \brief Warning text if the distance / frequency is outside the model's validity range.
    QString validityNote(double freqHz) const;

protected:
    TwoPort modelTwoPort(double freqHz) const override;
};

}  // namespace rf
