#include "blocks/AntennaBlock.h"

#include "dsp/Noise.h"

namespace rf {

AntennaBlock::AntennaBlock(int id) : Block(id) {
    addParameter(Parameter::number("gainDbi", "Gain", "dBi", 5.0, -20.0, 80.0));
    addParameter(Parameter::number("lossDb", "Pointing / polarization loss", "dB", 0.0, 0.0, 60.0));
    addParameter(Parameter::number("returnLossDb", "Return loss (VSWR)", "dB", 15.0, 0.0, 40.0));
    addParameter(Parameter::number("antennaTemperatureK", "Antenna noise temperature", "K", 290.0, 3.0, 2000.0, 0));
}

double AntennaBlock::effectiveGainDb() const { return number("gainDbi") - number("lossDb"); }

QString AntennaBlock::summary() const {
    return QString("Gain %1 dBi").arg(effectiveGainDb(), 0, 'f', 1);
}

double AntennaBlock::noiseFigureDb(double) const { return 0.0; }

Signal AntennaBlock::process(const Signal* input, QStringList&) const {
    const double a = dbToAmplitudeRatio(effectiveGainDb());
    Signal out = *input;
    for (Sample& x : out.samples) x *= a;
    // Environment noise at the terminals: independent of the antenna gain.
    if (input->noiseEnabled) {
        addThermalNoise(out, kBoltzmann * number("antennaTemperatureK"), 7919u * static_cast<unsigned>(id()) + 41u);
    }
    return out;
}

TwoPort AntennaBlock::modelTwoPort(double) const {
    TwoPort t;
    t.s21 = t.s12 = dbToAmplitudeRatio(effectiveGainDb());
    t.s11 = t.s22 = dbToAmplitudeRatio(-number("returnLossDb"));
    return t;
}

}  // namespace rf
