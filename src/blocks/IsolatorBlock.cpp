#include "blocks/IsolatorBlock.h"

namespace rf {

IsolatorBlock::IsolatorBlock(int id) : Block(id) {
    addParameter(Parameter::number("insertionLossDb", "Forward insertion loss", "dB", 0.5, 0.0, 20.0));
    addParameter(Parameter::number("isolationDb", "Reverse isolation", "dB", 20.0, 0.0, 60.0));
    addParameter(Parameter::number("returnLossDb", "Port return loss", "dB", 20.0, 0.0, 60.0));
}

QString IsolatorBlock::summary() const {
    return QString("IL %1 dB\nisolation %2 dB")
        .arg(number("insertionLossDb"), 0, 'f', 1)
        .arg(number("isolationDb"), 0, 'f', 0);
}

double IsolatorBlock::noiseFigureDb(double) const { return number("insertionLossDb"); }

Signal IsolatorBlock::process(const Signal* input, QStringList&) const {
    const double a = dbToAmplitudeRatio(-number("insertionLossDb"));
    Signal out = *input;
    for (Sample& x : out.samples) x *= a;
    return out;
}

TwoPort IsolatorBlock::modelTwoPort(double) const {
    TwoPort t;
    t.s21 = dbToAmplitudeRatio(-number("insertionLossDb"));
    t.s12 = dbToAmplitudeRatio(-number("isolationDb"));
    t.s11 = t.s22 = dbToAmplitudeRatio(-number("returnLossDb"));
    return t;
}

}  // namespace rf
