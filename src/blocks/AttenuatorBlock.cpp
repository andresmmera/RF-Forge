#include "blocks/AttenuatorBlock.h"

namespace rf {

AttenuatorBlock::AttenuatorBlock(int id) : Block(id) {
    addParameter(Parameter::number("lossDb", "Attenuation", "dB", 10.0, 0.0, 120.0));
    // Network analyzer only.
    addParameter(Parameter::number("returnLossDb", "Return loss (S11, S22)", "dB", 40.0, 0.0, 80.0));
}

QString AttenuatorBlock::summary() const {
    return QString("%1 dB").arg(number("lossDb"), 0, 'f', 1);
}

TwoPort AttenuatorBlock::modelTwoPort(double) const {
    const double transmission = dbToAmplitudeRatio(-number("lossDb"));
    // A passive pad cannot reflect more than the energy it does not transmit.
    const double maxReflection = std::sqrt(std::max(0.0, 1.0 - transmission * transmission));
    const double reflection = std::min(dbToAmplitudeRatio(-number("returnLossDb")), maxReflection);
    TwoPort t;
    t.s21 = t.s12 = transmission;
    t.s11 = t.s22 = reflection;
    return t;
}

Signal AttenuatorBlock::process(const Signal* input, QStringList&) const {
    const double amplitude = dbToAmplitudeRatio(-number("lossDb"));
    Signal out = *input;
    for (Sample& x : out.samples) x *= amplitude;
    return out;
}

double AttenuatorBlock::noiseFigureDb(double) const { return number("lossDb"); }  // passive: NF = loss

}  // namespace rf
