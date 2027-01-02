#include "blocks/QuadratureMixerBlock.h"

#include <cmath>
#include <stdexcept>

#include "dsp/AmplifierModel.h"
#include "dsp/Noise.h"
#include "dsp/Resample.h"

namespace rf {

QuadratureMixerBlock::QuadratureMixerBlock(int id) : Block(id) {
    addParameter(Parameter::number("loMHz", "LO frequency", "MHz", 2140.0, 0.001, 200000.0, 4));
    addParameter(Parameter::number("conversionGainDb", "Conversion gain (RF to I or Q)", "dB", 5.0, -40.0, 60.0));
    addParameter(Parameter::number("noiseFigureDb", "Noise figure (double sideband)", "dB", 12.0, 0.0, 40.0));
    addParameter(Parameter::number("ip1dBDbm", "Input P1dB", "dBm", 5.0, -40.0, 60.0));
    addParameter(Parameter::number("iip3Dbm", "Input IP3", "dBm", 16.0, -40.0, 80.0));
    addParameter(Parameter::number("iip2Dbm", "Input IP2", "dBm", 60.0, -40.0, 200.0));
    addParameter(Parameter::number("gainImbalanceDb", "I/Q gain imbalance", "dB", 0.3, -10.0, 10.0, 3));
    addParameter(Parameter::number("phaseImbalanceDeg", "I/Q phase imbalance", "deg", 2.0, -45.0, 45.0, 3));
    addParameter(Parameter::number("loLeakageDbm", "LO leakage at the RF input", "dBm", -70.0, -200.0, 30.0));
    addParameter(Parameter::number("phaseNoiseDbcHz", "LO phase noise at 1 MHz offset (-200: none)", "dBc/Hz", -200.0, -200.0, -60.0));
    addParameter(Parameter::number("loopBandwidthKHz", "LO loop bandwidth", "kHz", 100.0, 0.1, 10000.0));
    // Network analyzer only:
    addParameter(Parameter::number("rfReturnLossDb", "RF port return loss", "dB", 12.0, 0.0, 40.0));
    addParameter(Parameter::number("ifReturnLossDb", "I and Q port return loss", "dB", 12.0, 0.0, 40.0));
}

QString QuadratureMixerBlock::summary() const {
    return QString("LO %1 MHz\n%2 dB, NF %3 dB")
        .arg(number("loMHz"), 0, 'g', 8)
        .arg(number("conversionGainDb"), 0, 'f', 1)
        .arg(number("noiseFigureDb"), 0, 'f', 1);
}

double QuadratureMixerBlock::translatedFrequency(double rf) const { return std::abs(rf - number("loMHz") * 1e6); }
double QuadratureMixerBlock::noiseFigureDb(double) const { return number("noiseFigureDb"); }

StageSpec QuadratureMixerBlock::stageSpec(double centerFreqHz) const {
    StageSpec s = Block::stageSpec(centerFreqHz);
    s.oip3Dbm = number("iip3Dbm") + s.gainDb;
    s.op1dBDbm = number("ip1dBDbm") + s.gainDb - 1.0;
    s.noiseFoldingDb = 10.0 * std::log10(2.0);
    return s;
}

TwoPort QuadratureMixerBlock::modelTwoPort(double) const {
    TwoPort t;
    t.s21 = dbToAmplitudeRatio(number("conversionGainDb"));
    t.s12 = 0.03;  // reverse leakage, as in the Mixer block
    t.s11 = dbToAmplitudeRatio(-number("rfReturnLossDb"));
    t.s22 = dbToAmplitudeRatio(-number("ifReturnLossDb"));
    return t;
}

double QuadratureMixerBlock::imageRejectionDb() const {
    const double r = dbToAmplitudeRatio(number("gainImbalanceDb"));
    const double c = 2.0 * r * std::cos(number("phaseImbalanceDeg") * kPi / 180.0);
    const double image = 1.0 + r * r - c;
    return image < 1e-15 ? std::numeric_limits<double>::infinity() : 10.0 * std::log10((1.0 + r * r + c) / image);
}

std::vector<Signal> QuadratureMixerBlock::processPorts(const std::vector<const Signal*>& inputs, QStringList& log) const {
    const double lo = number("loMHz") * 1e6;
    const double gainDb = number("conversionGainDb");
    const double gain = dbToAmplitudeRatio(gainDb);

    Signal rf = *inputs.front();
    const double excessNoise = dbToPowerRatio(number("noiseFigureDb")) - 1.0;  // Block::run() does this for single-output blocks only
    if (rf.noiseEnabled) addThermalNoise(rf, kT0 * excessNoise, 7919u * static_cast<unsigned>(id()) + 17u);

    // RF port: input-referred data -> output-referred model. The model's own second-order term is switched off,
    // because here that product goes to the outputs directly.
    const AmplifierModel model({gainDb, number("ip1dBDbm") + gainDb - 1.0, number("iip3Dbm") + gainDb, 200.0});
    const double a2 = gain / std::sqrt(2.0 * dbmToWatts(number("iip2Dbm")));
    std::vector<double> direct(rf.samples.size());  // second-order product
    for (std::size_t n = 0; n < rf.samples.size(); ++n) {
        Sample& x = rf.samples[n];
        direct[n] = a2 * std::norm(x);
        x = rf.isReal ? Sample(model.amplifyReal(x.real()), 0.0) : model.amplify(x);
    }

    // A complex window is centred on the LO, so that z is the signal itself.
    const double offset = rf.isReal ? 0.0 : rf.centerFreqHz - lo;
    if (std::abs(offset) > 1e-9 * lo) {
        const double rate = rf.sampleRateHz + 2.0 * std::abs(offset);
        const double length = std::floor(static_cast<double>(rf.samples.size()) * rate / rf.sampleRateHz);
        if (length > 16e6) throw std::runtime_error("the LO is too far from the signal: the window around it is too large to simulate");
        Signal product;
        product.sampleRateHz = rf.sampleRateHz;
        product.centerFreqHz = 0.0;
        product.samples.assign(direct.begin(), direct.end());
        rf = resampleAndShift(rf, rate, lo, static_cast<std::size_t>(length));
        product = resampleAndShift(product, rate, 0.0, rf.samples.size());
        direct.resize(rf.samples.size());
        for (std::size_t n = 0; n < direct.size(); ++n) direct[n] = product.samples[n].real();
        log << QString("note: window widened to %1 MHz so that it is centred on the LO").arg(rate / 1e6, 0, 'f', 2);
    }

    const double halfPhase = number("phaseImbalanceDeg") * kPi / 360.0;
    const double gainI = dbToAmplitudeRatio(number("gainImbalanceDb") / 2.0), gainQ = 1.0 / gainI;
    const Sample phaseI = std::polar(gainI, -halfPhase), phaseQ = std::polar(gainQ, halfPhase);
    const Sample leakage = std::polar(gain * std::sqrt(dbmToWatts(number("loLeakageDbm"))), kPi / 4.0);  // equal DC in I and Q

    Signal i;
    i.sampleRateHz = rf.sampleRateHz;
    i.isReal = true;
    i.samples.resize(rf.samples.size());
    Signal q = i;
    const double step = lo / rf.sampleRateHz;  // real passband only
    std::vector<double> jitter;  // phase noise of the LO
    if (const PhaseNoise noise = phaseNoise(); noise.isOn() && rf.phaseNoiseEnabled) {
        jitter = noise.generate(rf.samples.size(), rf.sampleRateHz, 7919u * static_cast<unsigned>(id()) + 53u);
        log << QString("LO phase error %1 degrees rms").arg(noise.rmsRadians() * 180.0 / kPi, 0, 'f', 2);
    }
    for (std::size_t n = 0; n < rf.samples.size(); ++n) {
        // v * 2 exp(-j w t) = sqrt(2) z + products at twice the LO
        Sample z = rf.isReal ? rf.samples[n].real() * std::polar(std::sqrt(2.0), -2.0 * kPi * std::fmod(step * static_cast<double>(n), 1.0))
                                   : rf.samples[n];
        if (!jitter.empty()) z *= std::polar(1.0, -jitter[n]);  // the leakage mixes with the same LO, which cancels its phase noise
        i.samples[n] = std::sqrt(2.0) * ((z + leakage) * phaseI).real() + direct[n];
        q.samples[n] = std::sqrt(2.0) * ((z + leakage) * phaseQ).imag() + direct[n];
    }
    if (rf.isReal) log << "note: real-passband mixer: sum and difference products both appear; filter the unwanted one";
    const double irr = imageRejectionDb();
    log << (std::isinf(irr) ? QString("image rejection: perfect I/Q balance") : QString("image rejection from the I/Q imbalance: %1 dB").arg(irr, 0, 'f', 1));
    return {i, q};
}

}  // namespace rf
