#include "blocks/FilterBlock.h"

#include "dsp/FrequencyResponse.h"

namespace rf {
namespace {
const char* const kBandPass = "Band-pass";
const char* const kLowPass = "Low-pass";
const char* const kHighPass = "High-pass";
const char* const kBandStop = "Band-stop";
}  // namespace

FilterBlock::FilterBlock(int id) : Block(id) {
    addParameter(Parameter::choice("response", "Response",
                                   {kBandPass, kLowPass, kHighPass, kBandStop}, kBandPass));
    addParameter(Parameter::number("centerMHz", "Center / cutoff", "MHz", 2140.0, 0.001, 100000.0));
    addParameter(Parameter::number("bandwidthMHz", "3 dB bandwidth", "MHz", 40.0, 0.001, 100000.0));
    addParameter(Parameter::number("order", "Order", "", 4, 1, 20, 0));
    addParameter(Parameter::number("insertionLossDb", "Insertion loss", "dB", 1.0, 0.0, 100.0));
    // Network analyzer only.
    addParameter(Parameter::number("passbandReturnLossDb", "Passband return loss", "dB", 20.0, 0.0, 60.0));
}

bool FilterBlock::isParameterVisible(const QString& key) const {
    if (key != "bandwidthMHz") return true;
    const QString r = text("response");
    return r == kBandPass || r == kBandStop;
}

QString FilterBlock::summary() const {
    const QString r = text("response");
    const bool hasBandwidth = (r == kBandPass || r == kBandStop);
    return QString("%1, order %2\n%3 MHz%4, IL %5 dB")
        .arg(r)
        .arg(static_cast<int>(number("order")))
        .arg(number("centerMHz"), 0, 'f', 1)
        .arg(hasBandwidth ? QString(" / BW %1").arg(number("bandwidthMHz"), 0, 'f', 1) : QString())
        .arg(number("insertionLossDb"), 0, 'f', 1);
}

double FilterBlock::powerResponse(double f) const {
    const QString r = text("response");
    const double f0 = number("centerMHz") * 1e6;
    const double order2 = 2.0 * number("order");
    f = std::abs(f);  // real filter: symmetric response

    if (r == kLowPass) return 1.0 / (1.0 + std::pow(f / f0, order2));
    if (r == kHighPass) {
        if (f <= 0.0) return 0.0;
        return 1.0 / (1.0 + std::pow(f0 / f, order2));
    }
    // Band-pass / band-stop: Butterworth low-pass prototype mapped to |f - f0| / (BW/2).
    const double x = std::abs(f - f0) / (number("bandwidthMHz") * 1e6 / 2.0);
    const double bandPass = 1.0 / (1.0 + std::pow(x, order2));
    return (r == kBandStop) ? 1.0 - bandPass : bandPass;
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
