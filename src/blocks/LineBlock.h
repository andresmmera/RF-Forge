#pragma once
/// \file LineBlock.h
/// Matched transmission line / cable: delay and loss. The loss can be flat or
/// follow a coaxial-cable law, so broadband runs (CATV) show their tilt:
///
///   loss_dB(f) = L_ref * [ (1 - d) * sqrt(f / f_ref) + d * (f / f_ref) ]
///
/// where d is the (linear-in-f) dielectric share of the loss. In the
/// time-domain run only the loss applies (delay does not change a power
/// spectrum); the network analyzer also sees the delay as phase, which makes
/// reflections between mismatched blocks interfere (S11 ripple).

#include "core/Block.h"

namespace rf {

/// \brief Transmission line / cable with delay and (frequency-dependent) loss.
class LineBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("Line");

    explicit LineBlock(int id);

    Kind kind() const override { return Kind::Line; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    bool isPassive() const override { return true; }
    Signal process(const Signal* input, QStringList& log) const override;
    TwoPort modelTwoPort(double freqHz) const override;
    double noiseFigureDb(double centerFreqHz) const override;
    bool isParameterVisible(const QString& key) const override;

    /// Loss in dB at an absolute frequency.
    double lossDbAt(double freqHz) const;
};

}  // namespace rf
