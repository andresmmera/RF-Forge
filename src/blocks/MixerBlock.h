#pragma once
/// \file MixerBlock.h
/// \brief Mixer with a local oscillator: frequency down- or up-conversion.
/// \ingroup blocks
///
/// Three behaviours, chosen automatically from the signal and its window:
///  * **Complex baseband, window without the LO**: single-sideband conversion.
///    The signal centre moves to |f_RF - f_LO| (difference) or f_RF + f_LO (sum);
///    a spectrum that ends up mirrored (LO above RF) is conjugated.
///  * **Complex baseband, window that contains the LO** (difference mode): a real
///    mixer is a multiplier, so every component lands on |f - f_LO|. The part of
///    the window above the LO is shifted down, the part below it is *mirrored* and
///    shifted up, and both end up on the same IF. This is how an interferer at the
///    **image frequency** (f_LO - IF) falls on top of the wanted signal. Put both
///    signals in one window by feeding them into a Combiner.
///  * **Real passband** (wideband): the waveform is multiplied by 2 cos(2 pi f_LO t),
///    so both the sum and the difference product appear at 0 dB relative to the
///    conversion gain, together with any other product that falls inside
///    0..fs/2. Use a filter afterwards, exactly like in a real receiver.
///
/// The RF port is nonlinear (compression and IP3 come from the datasheet-style
/// parameters, input referred). Noise figure is a parameter.

#include "core/Block.h"
#include "dsp/PhaseNoise.h"

namespace rf {

/// \brief Mixer with local oscillator (frequency translation, conversion gain, nonlinearity).
class MixerBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("Mixer");
    explicit MixerBlock(int id);

    Kind kind() const override { return Kind::Mixer; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    Signal process(const Signal* input, QStringList& log) const override;
    double translatedFrequency(double freqHz) const override;
    double noiseFigureDb(double centerFreqHz) const override;
    StageSpec stageSpec(double centerFreqHz) const override;

protected:
    TwoPort modelTwoPort(double freqHz) const override;
    bool handlesSParameterFile() const override { return true; }

private:
    PhaseNoise phaseNoise() const { return {number("phaseNoiseDbcHz"), number("loopBandwidthKHz") * 1e3}; }
    double outputFrequency(double rfHz, bool* inverted) const;
    /// Difference conversion of a window that contains the LO: both sides fold onto the IF.
    Signal foldAroundLo(const Signal& amplified) const;
};

}  // namespace rf
