#include "blocks/DiplexerBlock.h"

#include "dsp/FrequencyResponse.h"
#include "dsp/Noise.h"

namespace rf {

DiplexerBlock::DiplexerBlock(int id) : Block(id) {
    addParameter(Parameter::number("crossoverMHz", "Crossover frequency", "MHz", 1000.0, 0.001, 100000.0, 2));
    addParameter(Parameter::number("order", "Filter order", "", 5, 1, 12, 0));
    addParameter(Parameter::number("insertionLossDb", "Insertion loss", "dB", 0.5, 0.0, 30.0));
    addParameter(Parameter::number("returnLossDb", "Passband return loss", "dB", 20.0, 0.0, 60.0));
}

double DiplexerBlock::powerResponse(double f, int outputPort) const {
    const double fc = number("crossoverMHz") * 1e6;
    const double n2 = 2.0 * number("order");
    f = std::abs(f);
    if (outputPort == 0) return 1.0 / (1.0 + std::pow(f / fc, n2));          // low-pass
    return f <= 0.0 ? 0.0 : 1.0 / (1.0 + std::pow(fc / f, n2));              // high-pass
}

QString DiplexerBlock::summary() const {
    return QString("Crossover %1 MHz\norder %2, IL %3 dB")
        .arg(number("crossoverMHz"), 0, 'f', 0)
        .arg(static_cast<int>(number("order")))
        .arg(number("insertionLossDb"), 0, 'f', 1);
}

std::vector<Signal> DiplexerBlock::processPorts(const std::vector<const Signal*>& inputs, QStringList&) const {
    const double il = dbToPowerRatio(number("insertionLossDb"));
    Signal base = *inputs.front();
    if (base.noiseEnabled && il > 1.000001) addThermalNoise(base, kT0 * (il - 1.0), 7919u * static_cast<unsigned>(id()) + 29u);
    const double lossAmplitude = dbToAmplitudeRatio(-number("insertionLossDb"));

    std::vector<Signal> outputs;
    for (int port = 0; port < 2; ++port) {
        outputs.push_back(applyAmplitudeResponse(base, [&](double f) {
            return std::sqrt(powerResponse(f, port)) * lossAmplitude;
        }));
    }
    return outputs;
}

/// Reflective, lossless-style model like the Filter block (see FilterBlock::modelTwoPort).
TwoPort DiplexerBlock::modelTwoPortBetween(double freqHz, int, int outputPort) const {
    const double pass = powerResponse(freqHz, outputPort);
    const double transmitted = pass * dbToPowerRatio(-number("insertionLossDb"));
    const double rho = dbToAmplitudeRatio(-number("returnLossDb"));
    const double reflected = std::min(1.0 - transmitted, (1.0 - pass) + pass * rho * rho);
    TwoPort t;
    t.s21 = t.s12 = std::sqrt(transmitted);
    t.s11 = t.s22 = Complex(0.0, std::sqrt(std::max(0.0, reflected)));
    return t;
}

}  // namespace rf
