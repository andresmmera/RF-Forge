#include "blocks/TiltBlock.h"

#include <algorithm>

#include "dsp/FrequencyResponse.h"

namespace rf {
namespace {
const char* const kLinear = "Linear in frequency";
const char* const kCable = "Cable (sqrt f)";
}  // namespace

TiltBlock::TiltBlock(int id) : Block(id) {
    addParameter(Parameter::number("startMHz", "Start frequency", "MHz", 54.0, 0.0, 100000.0, 1));
    addParameter(Parameter::number("gainStartDb", "Gain at start", "dB", -15.0, -100.0, 100.0));
    addParameter(Parameter::number("stopMHz", "Stop frequency", "MHz", 1002.0, 0.001, 100000.0, 1));
    addParameter(Parameter::number("gainStopDb", "Gain at stop", "dB", 0.0, -100.0, 100.0));
    addParameter(Parameter::choice("shape", "Slope shape", {kCable, kLinear}, kCable));
}

double TiltBlock::gainDbAt(double freqHz) const {
    const double f1 = number("startMHz") * 1e6, f2 = number("stopMHz") * 1e6;
    const double g1 = number("gainStartDb"), g2 = number("gainStopDb");
    if (f2 <= f1) return g1;
    const double f = std::clamp(std::abs(freqHz), f1, f2);  // flat outside the band
    const double t = (text("shape") == kLinear) ? (f - f1) / (f2 - f1)
                                                : (std::sqrt(f) - std::sqrt(f1)) / (std::sqrt(f2) - std::sqrt(f1));
    return g1 + (g2 - g1) * t;
}

QString TiltBlock::summary() const {
    return QString("%1 dB @ %2 MHz\n%3 dB @ %4 MHz")
        .arg(number("gainStartDb"), 0, 'f', 1)
        .arg(number("startMHz"), 0, 'f', 0)
        .arg(number("gainStopDb"), 0, 'f', 1)
        .arg(number("stopMHz"), 0, 'f', 0);
}

Signal TiltBlock::process(const Signal* input, QStringList&) const {
    return applyAmplitudeResponse(*input, [this](double f) { return dbToAmplitudeRatio(gainDbAt(f)); });
}

TwoPort TiltBlock::modelTwoPort(double freqHz) const {
    TwoPort t;
    t.s21 = t.s12 = dbToAmplitudeRatio(gainDbAt(freqHz));
    return t;
}

double TiltBlock::noiseFigureDb(double centerFreqHz) const { return std::max(0.0, -gainDbAt(centerFreqHz)); }  // passive part

}  // namespace rf
