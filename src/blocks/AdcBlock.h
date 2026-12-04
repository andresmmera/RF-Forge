#pragma once
/// \file AdcBlock.h
/// \brief Analog-to-digital converter: N-bit uniform quantizer with clipping.
/// \ingroup blocks
///
/// Quantizes I and Q (complex baseband) or the real waveform (real passband)
/// with a mid-rise quantizer. The quantization noise is white,
/// Delta^2/12 per real component, and clipping happens beyond full scale. An
/// ideal N-bit converter reaches SQNR = 6.02 N + 1.76 dB for a full-scale
/// sine, which is why gain control (AGC) matters in a receiver.

#include "core/Block.h"

namespace rf {

/// \brief Analog-to-digital converter block (quantization noise and clipping).
class AdcBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("ADC");
    explicit AdcBlock(int id);

    Kind kind() const override { return Kind::Adc; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    Signal process(const Signal* input, QStringList& log) const override;

protected:
    TwoPort modelTwoPort(double) const override { return TwoPort::thru(); }
};

}  // namespace rf
