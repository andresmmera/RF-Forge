#pragma once
/// \file AmplifierModel.h
/// Memoryless nonlinear amplifier model for complex-baseband simulation,
/// parameterised with datasheet numbers (gain, OP1dB, OIP3, OIP2).
///
/// ------------------------------------------------------------------------
/// Maths (envelope x has |x|^2 = power in Watts, P = |x|^2)
/// ------------------------------------------------------------------------
/// Odd-order response (carries the in-band signal, compression and IM3):
///
///     y = G * x * (1 + c3 * P + c5 * P^2)
///
///  * c3 = -1 / IIP3.  For two tones of power Pin each, the IM3 product has
///    amplitude G*|c3|*e^3 versus G*e for the fundamental, so they meet at
///    Pin = IIP3 (the definition of the intercept point).
///  * c5 is solved so that the single-tone gain drops exactly 1 dB at the
///    input-referred P1dB. With c5 = 0 the model has P1dB = IIP3 - 9.64 dB,
///    the classic cubic-nonlinearity relationship.
///  * Beyond the output-amplitude maximum of the polynomial the output is
///    held constant (hard saturation) so the model never "folds back".
///
/// Even-order response (IM2 / DC product):
///
///     w = G * a2 * |x|^2,   a2 = 1 / sqrt(2 * IIP2)
///
/// This is a real, low-frequency term (true frequency near 0 Hz). The
/// second-harmonic part at 2*fc is not modelled. See AmplifierBlock for how
/// the low-frequency term is placed in the simulated window.
///
/// Real-passband mode (wideband signals, Signal::isReal)
/// ------------------------------------------------------------------------
/// The same specs drive a polynomial on the real waveform v (v^2 = power):
///
///     y = G * (v + b2 v^2 + b3 v^3 + b5 v^5)
///     b2 = 1/sqrt(2 IIP2),  b3 = (2/3) c3,  b5 = (2/5) c5
///
/// The factors 2/3 and 2/5 convert between the envelope coefficients above and
/// the real waveform (a cos^3 term has fundamental 3/4, cos^5 has 5/8). The
/// compression point and the IM3 intercept are therefore the same as in the
/// envelope model, and now the even-order products (CSO, IM2: f1 +/- f2) and
/// the 3rd-order products f1+f2+f3 are produced exactly. Output saturates at
/// the first turning point of the polynomial on each side.
///
/// Datasheet convention: the public specs are *output*-referred
/// (OP1dB, OIP3, OIP2) and converted to input-referred internally:
///   IP1dB = OP1dB - G + 1 dB,  IIP3 = OIP3 - G,  IIP2 = OIP2 - G.
/// ------------------------------------------------------------------------

#include <QString>
#include <QStringList>

#include "core/Signal.h"

namespace rf {

/// \brief Memoryless amplifier nonlinearity driven by datasheet numbers.
class AmplifierModel {
public:
    /// \brief Output-referred datasheet values of an amplifier.
    struct Specs {
        double gainDb;
        double outputP1dBDbm;
        double outputIp3Dbm;
        double outputIp2Dbm;
    };

    /// Derives all polynomial coefficients from the datasheet numbers.
    explicit AmplifierModel(const Specs& specs);

    /// Odd-order (in-band) response for one complex envelope sample.
    Sample amplify(Sample x) const;
    /// Real second-order product (centred at 0 Hz true frequency).
    double secondOrderProduct(Sample x) const;
    /// Complete response for one sample of a real passband waveform.
    double amplifyReal(double v) const;
    /// Non-empty if OIP3 and OP1dB are physically implausible together.
    QString consistencyWarning() const;

private:
    void computeSaturation();
    void computeRealSaturation();

    Specs specs_;
    double gain_ = 1.0;  ///< Linear *amplitude* gain G.
    double c3_ = 0.0;    ///< 1/W
    double c5_ = 0.0;    ///< 1/W^2
    double a2_ = 0.0;    ///< 1/sqrt(W)
    bool hasSaturation_ = false;
    double saturationInput_ = 0.0;   ///< |x| where the polynomial peaks.
    double saturationOutput_ = 0.0;  ///< Polynomial output amplitude (before G) at that point.

    // Real-passband polynomial (see above).
    double b2_ = 0.0, b3_ = 0.0, b5_ = 0.0;
    double clipPositive_ = 0.0, clipNegative_ = 0.0;  ///< Input limits (infinity = none).
};

/// \brief Passes a signal through the model: real-passband or envelope response, whichever fits the
/// signal. Notes about products that cannot be shown go to `log`.
Signal amplifySignal(const Signal& in, const AmplifierModel& model, QStringList& log);

}  // namespace rf
