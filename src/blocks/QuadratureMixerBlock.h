#pragma once
/// \file QuadratureMixerBlock.h
/// \brief Quadrature (I/Q) down-converter: two mixers driven by the same LO, 90 degrees apart.
/// \ingroup blocks
///
/// With the RF signal written around the LO, v = sqrt(2) Re{ z exp(j 2 pi f_LO t) }, the two mixers give
///
///     I =  v * 2 cos(2 pi f_LO t)  ->  sqrt(2) Re{z}
///     Q = -v * 2 sin(2 pi f_LO t)  ->  sqrt(2) Im{z}
///
/// Both outputs are *real* signals (Signal::isReal): they are what flows on two wires, so each one alone
/// cannot tell f_LO + f from f_LO - f. Together they can: the I/Q Combiner block restores z. The conversion
/// gain is from the RF input to each output, as in the data sheet of an I/Q demodulator.
///
/// Complex-baseband input: only the difference products exist. If the window is not centred on the LO it is
/// widened until it is. Real-passband input: the sum products appear as well, as with the Mixer block.
///
/// Impairments that matter in a zero-IF receiver:
///  * **Gain and phase imbalance** between I and Q: a part of z* is added to z (the image).
///    Image rejection = (1 + 2 r cos(phi) + r^2) / (1 - 2 r cos(phi) + r^2), r = amplitude ratio.
///  * **LO leakage** that reaches the RF input is converted to 0 Hz (DC offset), shared equally by I and Q.
///  * **Second-order distortion** (IIP2): the product a2 |x|^2, at the difference of two RF frequencies,
///    reaches both outputs without being converted. Two tones of power P at the input give it at
///    2 P - IIP2 + gain.
///
/// The noise figure is the double-sideband one: at zero IF the signal occupies both sides of the LO.
/// 1/f noise and LO phase noise are not modelled.

#include "core/Block.h"
#include "dsp/PhaseNoise.h"

namespace rf {

/// \brief I/Q down-converter: one RF input, real I and Q outputs.
class QuadratureMixerBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("Quadrature Mixer");
    explicit QuadratureMixerBlock(int id);

    Kind kind() const override { return Kind::QuadratureMixer; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    int outputCount() const override { return 2; }
    QString outputName(int index) const override { return index == 0 ? "I" : "Q"; }
    std::vector<Signal> processPorts(const std::vector<const Signal*>& inputs, QStringList& log) const override;
    double translatedFrequency(double freqHz) const override;
    double noiseFigureDb(double centerFreqHz) const override;
    StageSpec stageSpec(double centerFreqHz) const override;

    /// \brief Image rejection that follows from the gain and phase imbalance; infinity if there is none.
    double imageRejectionDb() const;

protected:
    TwoPort modelTwoPort(double freqHz) const override;

private:
    PhaseNoise phaseNoise() const { return {number("phaseNoiseDbcHz"), number("loopBandwidthKHz") * 1e3}; }
};

}  // namespace rf
