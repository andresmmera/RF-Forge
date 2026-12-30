#pragma once
/// \file TiltBlock.h
/// Gain slope across a band: an equalizer (to cancel cable tilt) or a
/// "pre-tilt". Gain is specified at a start and a stop frequency and
/// interpolated in between, either linearly in frequency or following a
/// cable-like sqrt(f) law; it is held constant outside the band.
/// Matched and zero phase.

#include "core/Block.h"

namespace rf {

/// \brief Gain slope / equalizer between two frequencies.
class TiltBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("Tilt");

    explicit TiltBlock(int id);

    Kind kind() const override { return Kind::Tilt; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    bool isPassive() const override { return true; }
    Signal process(const Signal* input, QStringList& log) const override;
    TwoPort modelTwoPort(double freqHz) const override;
    double noiseFigureDb(double centerFreqHz) const override;

    /// Gain in dB at an absolute frequency.
    double gainDbAt(double freqHz) const;
};

}  // namespace rf
