#pragma once
/// \file AdcBlock.h
/// \brief Analog-to-digital converter: sampling, N-bit uniform quantizer and clipping.
/// \ingroup blocks
///
/// ### Sampling
/// With a sampling rate Fs, the block evaluates the real RF or IF waveform
/// sqrt(2) Re{ x(t) exp(j 2 pi fc t) } at the instants n / Fs. The output is a
/// real signal from 0 to Fs/2, in which everything above Fs/2 has folded
/// back (aliasing), as in a real converter without an anti-aliasing filter.
/// Only what the simulated window holds can fold. A complex signal centred on
/// 0 Hz has no carrier: its I and Q are sampled separately and it stays complex.
/// With a rate of 0 the samples of the simulation are used as they are.
///
/// ### Quantization
/// A mid-rise quantizer acts on the real waveform, or on I and Q. Its noise is
/// white, Delta^2/12 per real component, and clipping happens beyond full scale.
/// An ideal N-bit converter reaches SQNR = 6.02 N + 1.76 dB for a full-scale
/// sine, which is why gain control (AGC) matters in a receiver. The noise fills
/// 0..Fs/2, so a sampling rate also gives the converter a noise figure.

#include "core/Block.h"

namespace rf {

/// \brief Analog-to-digital converter block (aliasing, quantization noise and clipping).
class AdcBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("ADC");
    explicit AdcBlock(int id);

    Kind kind() const override { return Kind::Adc; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    Signal process(const Signal* input, QStringList& log) const override;
    /// \brief Where a frequency appears between 0 and Fs/2.
    double translatedFrequency(double freqHz) const override;
    /// \brief Noise figure due to the quantization noise (0 dB without a sampling rate: its density is unknown).
    double noiseFigureDb(double) const override;
    double injectedNoiseFigureDb(double) const override { return 0.0; }  // the quantizer makes the noise itself

protected:
    TwoPort modelTwoPort(double) const override { return TwoPort::thru(); }

private:
    double samplingRateHz() const { return number("samplingRateMHz") * 1e6; }
    double idealSqnrDb() const { return 6.02 * number("bits") + 1.76; }
    Signal sample(const Signal& input, QStringList& log) const;
};

}  // namespace rf
