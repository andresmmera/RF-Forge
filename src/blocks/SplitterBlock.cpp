#include "blocks/SplitterBlock.h"

namespace rf {

SplitterBlock::SplitterBlock(int id) : Block(id) {
    addParameter(Parameter::number("ways", "Number of outputs", "", 2, 2, 8, 0));
    addParameter(Parameter::number("excessLossDb", "Excess loss (beyond 10 log N)", "dB", 0.3, 0.0, 20.0));
    addParameter(Parameter::number("returnLossDb", "Port return loss", "dB", 20.0, 0.0, 60.0));
}

double SplitterBlock::transmission() const {
    return dbToPowerRatio(-number("excessLossDb")) / number("ways");
}

QString SplitterBlock::summary() const {
    const double loss = -10.0 * std::log10(transmission());
    return QString("1:%1 splitter\n%2 dB per output").arg(static_cast<int>(number("ways"))).arg(loss, 0, 'f', 2);
}

std::vector<Signal> SplitterBlock::processPorts(const std::vector<const Signal*>& inputs, QStringList&) const {
    const Signal& in = *inputs.front();
    const double t = transmission();
    std::vector<Signal> outputs(static_cast<std::size_t>(outputCount()), in);
    unsigned salt = 31;
    for (Signal& out : outputs) {
        for (Sample& x : out.samples) x *= std::sqrt(t);
        addPassiveNoise(out, in, t, salt++);  // each leg is a passive attenuator at 290 K
    }
    return outputs;
}

TwoPort SplitterBlock::modelTwoPort(double) const {
    TwoPort t;
    t.s21 = t.s12 = std::sqrt(transmission());
    t.s11 = t.s22 = dbToAmplitudeRatio(-number("returnLossDb"));
    return t;
}

}  // namespace rf
