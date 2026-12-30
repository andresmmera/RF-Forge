#include "blocks/FilterBlock.h"

#include "dsp/FrequencyResponse.h"

namespace rf {
namespace {
const char* const kBandPass = "Band-pass";
const char* const kLowPass = "Low-pass";
const char* const kHighPass = "High-pass";
const char* const kBandStop = "Band-stop";
}  // namespace

namespace {
const char* const kButterworth = "Butterworth";
const char* const kChebyshev1 = "Chebyshev I";
const char* const kChebyshev2 = "Chebyshev II";
const char* const kElliptic = "Elliptic";

FilterApproximation toApproximation(const QString& name) {
    if (name == kChebyshev1) return FilterApproximation::Chebyshev1;
    if (name == kChebyshev2) return FilterApproximation::Chebyshev2;
    if (name == kElliptic) return FilterApproximation::Elliptic;
    return FilterApproximation::Butterworth;
}
}  // namespace

FilterBlock::FilterBlock(int id) : Block(id) {
    addParameter(Parameter::choice("response", "Response",
                                   {kBandPass, kLowPass, kHighPass, kBandStop}, kBandPass));
    addParameter(Parameter::choice("approximation", "Approximation (mask)",
                                   {kButterworth, kChebyshev1, kChebyshev2, kElliptic}, kButterworth));
    addParameter(Parameter::number("centerMHz", "Center / cutoff (edge)", "MHz", 2140.0, 0.001, 100000.0, 4));
    addParameter(Parameter::number("bandwidthMHz", "Bandwidth (-3 dB / ripple edge / stop edge)", "MHz", 40.0, 0.0001, 100000.0, 4));
    addParameter(Parameter::number("order", "Order", "", 4, 1, 20, 0));
    addParameter(Parameter::number("rippleDb", "Passband ripple", "dB", 0.5, 0.01, 3.0, 2));
    addParameter(Parameter::number("stopbandDb", "Stopband attenuation", "dB", 40.0, 10.0, 120.0, 1));
    addParameter(Parameter::number("insertionLossDb", "Insertion loss", "dB", 1.0, 0.0, 100.0));
    // Network analyzer only.
    addParameter(Parameter::number("passbandReturnLossDb", "Passband return loss", "dB", 20.0, 0.0, 60.0));
}

bool FilterBlock::isParameterVisible(const QString& key) const {
    const QString approx = text("approximation");
    if (key == "bandwidthMHz") {
        const QString r = text("response");
        return r == kBandPass || r == kBandStop;
    }
    if (key == "rippleDb") return approx == kChebyshev1 || approx == kElliptic;
    if (key == "stopbandDb") return approx == kChebyshev2 || approx == kElliptic;
    return true;
}

QString FilterBlock::summary() const {
    const QString r = text("response");
    const bool hasBandwidth = (r == kBandPass || r == kBandStop);
    return QString("%1 %2, order %3\n%4 MHz%5, IL %6 dB")
        .arg(text("approximation"), r)
        .arg(static_cast<int>(number("order")))
        .arg(number("centerMHz"), 0, 'g', 6)
        .arg(hasBandwidth ? QString(" / BW %1").arg(number("bandwidthMHz"), 0, 'g', 6) : QString())
        .arg(number("insertionLossDb"), 0, 'f', 1);
}

const FilterPrototype& FilterBlock::prototype() const {
    const QString key = QString("%1|%2|%3|%4").arg(text("approximation")).arg(number("order")).arg(number("rippleDb")).arg(number("stopbandDb"));
    if (!prototype_ || key != prototypeKey_) {
        prototype_ = std::make_shared<FilterPrototype>(toApproximation(text("approximation")), static_cast<int>(number("order")),
                                                       number("rippleDb"), number("stopbandDb"));
        prototypeKey_ = key;
    }
    return *prototype_;
}

/// Maps the frequency onto the normalised low-pass prototype and returns |H|^2:
///   low-pass x = f/f0;  high-pass x = f0/f;
///   band-pass x = |f-f0|/(BW/2);  band-stop x = (BW/2)/|f-f0|.
double FilterBlock::powerResponse(double f) const {
    const QString r = text("response");
    const double f0 = number("centerMHz") * 1e6;
    const FilterPrototype& proto = prototype();
    const double huge = 1e30;
    f = std::abs(f);  // real filter: symmetric response

    if (r == kLowPass) return proto.powerGain(f / f0);
    if (r == kHighPass) return f <= 0.0 ? 0.0 : proto.powerGain(f0 / f);
    const double halfBandwidth = number("bandwidthMHz") * 1e6 / 2.0;
    const double distance = std::abs(f - f0);
    if (r == kBandStop) return proto.powerGain(distance > 0.0 ? halfBandwidth / distance : huge);
    return proto.powerGain(distance / halfBandwidth);  // band-pass
}

/// Reflective (lossless-style) filter: what is not transmitted is reflected.
///   |S21|^2 = H(f) * IL,   |S11|^2 = (1 - H) + H * rho^2   (capped by passivity)
/// S11/S22 carry a +90 degree phase so the two-port is consistent (unitary)
/// for a symmetric lossless network. Delay is not modelled.
TwoPort FilterBlock::modelTwoPort(double freqHz) const {
    const double pass = powerResponse(freqHz);
    const double transmitted = pass * dbToPowerRatio(-number("insertionLossDb"));
    const double rho = dbToAmplitudeRatio(-number("passbandReturnLossDb"));
    const double reflected = std::min(1.0 - transmitted, (1.0 - pass) + pass * rho * rho);
    TwoPort t;
    t.s21 = t.s12 = std::sqrt(transmitted);
    t.s11 = t.s22 = Complex(0.0, std::sqrt(std::max(0.0, reflected)));
    return t;
}

Signal FilterBlock::process(const Signal* input, QStringList&) const {
    const double lossAmplitude = dbToAmplitudeRatio(-number("insertionLossDb"));
    return applyAmplitudeResponse(*input, [&](double f) { return std::sqrt(powerResponse(f)) * lossAmplitude; });
}

double FilterBlock::noiseFigureDb(double) const { return number("insertionLossDb"); }  // passive: NF = insertion loss

}  // namespace rf
