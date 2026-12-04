#include "blocks/CouplerBlock.h"

namespace rf {

CouplerBlock::CouplerBlock(int id) : Block(id) {
    addParameter(Parameter::number("couplingDb", "Coupling", "dB", 20.0, 3.0, 60.0));
    addParameter(Parameter::number("excessLossDb", "Excess (insertion) loss", "dB", 0.2, 0.0, 20.0));
    addParameter(Parameter::number("returnLossDb", "Port return loss", "dB", 25.0, 0.0, 60.0));
}

double CouplerBlock::coupledTransmission() const { return dbToPowerRatio(-number("couplingDb")); }
double CouplerBlock::throughTransmission() const {
    return (1.0 - coupledTransmission()) * dbToPowerRatio(-number("excessLossDb"));
}

QString CouplerBlock::summary() const {
    return QString("%1 dB coupler\nthrough %2 dB")
        .arg(number("couplingDb"), 0, 'f', 1)
        .arg(-10.0 * std::log10(throughTransmission()), 0, 'f', 2);
}

std::vector<Signal> CouplerBlock::processPorts(const std::vector<const Signal*>& inputs, QStringList&) const {
    const Signal& in = *inputs.front();
    std::vector<Signal> outputs(2, in);
    const double t[2] = {throughTransmission(), coupledTransmission()};
    for (int i = 0; i < 2; ++i) {
        for (Sample& x : outputs[static_cast<std::size_t>(i)].samples) x *= std::sqrt(t[i]);
        addPassiveNoise(outputs[static_cast<std::size_t>(i)], in, t[i], 51u + static_cast<unsigned>(i));
    }
    return outputs;
}

TwoPort CouplerBlock::modelTwoPortBetween(double, int, int outputPort) const {
    TwoPort t;
    t.s21 = t.s12 = std::sqrt(outputPort == 0 ? throughTransmission() : coupledTransmission());
    t.s11 = t.s22 = dbToAmplitudeRatio(-number("returnLossDb"));
    return t;
}

}  // namespace rf
