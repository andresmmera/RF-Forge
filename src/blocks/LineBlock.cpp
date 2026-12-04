#include "blocks/LineBlock.h"

#include "dsp/FrequencyResponse.h"

namespace rf {
namespace {
const char* const kFlat = "Flat";
const char* const kCoax = "Coax (sqrt f)";
}  // namespace

LineBlock::LineBlock(int id) : Block(id) {
    addParameter(Parameter::number("delayNs", "Electrical delay", "ns", 2.0, 0.0, 100000.0, 3));
    addParameter(Parameter::choice("lossLaw", "Loss versus frequency", {kFlat, kCoax}, kFlat));
    addParameter(Parameter::number("lossDb", "Loss (at reference frequency)", "dB", 0.2, 0.0, 200.0));
    addParameter(Parameter::number("refFreqMHz", "Reference frequency", "MHz", 1000.0, 1.0, 100000.0, 1));
    addParameter(Parameter::number("dielectricPercent", "Dielectric share (linear in f)", "%", 10.0, 0.0, 100.0, 1));
}

bool LineBlock::isParameterVisible(const QString& key) const {
    if (key == "refFreqMHz" || key == "dielectricPercent") return text("lossLaw") == kCoax;
    return true;
}

double LineBlock::lossDbAt(double freqHz) const {
    const double loss = number("lossDb");
    if (text("lossLaw") == kFlat) return loss;
    const double x = std::abs(freqHz) / (number("refFreqMHz") * 1e6);
    const double d = number("dielectricPercent") / 100.0;
    return loss * ((1.0 - d) * std::sqrt(x) + d * x);
}

QString LineBlock::summary() const {
    if (text("lossLaw") == kFlat) {
        return QString("Delay %1 ns\nLoss %2 dB").arg(number("delayNs"), 0, 'f', 2).arg(number("lossDb"), 0, 'f', 2);
    }
    return QString("Coax %1 dB @ %2 MHz\nDelay %3 ns")
        .arg(number("lossDb"), 0, 'f', 1)
        .arg(number("refFreqMHz"), 0, 'f', 0)
        .arg(number("delayNs"), 0, 'f', 1);
}

Signal LineBlock::process(const Signal* input, QStringList&) const {
    if (text("lossLaw") == kFlat) {
        const double amplitude = dbToAmplitudeRatio(-number("lossDb"));
        Signal out = *input;
        for (Sample& x : out.samples) x *= amplitude;
        return out;
    }
    return applyAmplitudeResponse(*input, [this](double f) { return dbToAmplitudeRatio(-lossDbAt(f)); });
}

TwoPort LineBlock::modelTwoPort(double freqHz) const {
    TwoPort t;
    t.s21 = t.s12 = dbToAmplitudeRatio(-lossDbAt(freqHz)) *
                    std::polar(1.0, -2.0 * kPi * freqHz * number("delayNs") * 1e-9);
    return t;  // perfectly matched: S11 = S22 = 0
}

double LineBlock::noiseFigureDb(double centerFreqHz) const { return lossDbAt(centerFreqHz); }  // passive

}  // namespace rf
