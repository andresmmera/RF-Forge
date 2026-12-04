#include "blocks/MixerBlock.h"

#include "dsp/AmplifierModel.h"

namespace rf {
namespace {
const char* const kDifference = "Difference (down: |RF - LO|)";
const char* const kSum = "Sum (up: RF + LO)";
}  // namespace

MixerBlock::MixerBlock(int id) : Block(id) {
    addParameter(Parameter::number("loMHz", "LO frequency", "MHz", 3000.0, 0.001, 200000.0, 3));
    addParameter(Parameter::choice("mode", "Conversion", {kDifference, kSum}, kDifference));
    addParameter(Parameter::number("conversionGainDb", "Conversion gain", "dB", -7.0, -40.0, 40.0));
    addParameter(Parameter::number("noiseFigureDb", "Noise figure", "dB", 7.5, 0.0, 40.0));
    addParameter(Parameter::number("ip1dBDbm", "Input P1dB", "dBm", 0.0, -40.0, 60.0));
    addParameter(Parameter::number("iip3Dbm", "Input IP3", "dBm", 10.0, -40.0, 80.0));
    // Network analyzer only:
    addParameter(Parameter::number("rfReturnLossDb", "RF port return loss", "dB", 12.0, 0.0, 40.0));
    addParameter(Parameter::number("ifReturnLossDb", "IF port return loss", "dB", 12.0, 0.0, 40.0));
}

double MixerBlock::outputFrequency(double rf, bool* inverted) const {
    const double lo = number("loMHz") * 1e6;
    if (text("mode") == kSum) {
        if (inverted) *inverted = false;
        return rf + lo;
    }
    if (inverted) *inverted = lo > rf;  // high-side LO mirrors the spectrum
    return std::abs(rf - lo);
}

double MixerBlock::translatedFrequency(double rf) const { return outputFrequency(rf, nullptr); }

QString MixerBlock::summary() const {
    return QString("LO %1 MHz\n%2 dB, NF %3 dB")
        .arg(number("loMHz"), 0, 'f', 0)
        .arg(number("conversionGainDb"), 0, 'f', 1)
        .arg(number("noiseFigureDb"), 0, 'f', 1);
}

double MixerBlock::noiseFigureDb(double) const { return number("noiseFigureDb"); }

StageSpec MixerBlock::stageSpec(double centerFreqHz) const {
    StageSpec s = Block::stageSpec(centerFreqHz);
    s.noiseFigureDb = number("noiseFigureDb");
    s.oip3Dbm = number("iip3Dbm") + s.gainDb;
    s.op1dBDbm = number("ip1dBDbm") + s.gainDb - 1.0;
    return s;
}

TwoPort MixerBlock::modelTwoPort(double) const {
    TwoPort t;
    t.s21 = dbToAmplitudeRatio(number("conversionGainDb"));
    t.s12 = 0.03;  // reverse leakage (not a conversion path)
    t.s11 = dbToAmplitudeRatio(-number("rfReturnLossDb"));
    t.s22 = dbToAmplitudeRatio(-number("ifReturnLossDb"));
    return t;
}

Signal MixerBlock::process(const Signal* input, QStringList& log) const {
    double gainDb = number("conversionGainDb");
    Signal shaped;
    const Signal* in = input;
    if (usesSParameterFile()) {
        shaped = shapeByFile(*input, &gainDb);
        in = &shaped;
    }
    // Input-referred datasheet numbers -> output-referred model; OIP2 effectively off.
    const AmplifierModel model({gainDb, number("ip1dBDbm") + gainDb - 1.0, number("iip3Dbm") + gainDb, 200.0});

    Signal out = *in;
    if (in->isReal) {
        const double step = number("loMHz") * 1e6 / in->sampleRateHz;
        for (std::size_t n = 0; n < out.samples.size(); ++n) {
            const double phase = 2.0 * kPi * std::fmod(step * static_cast<double>(n), 1.0);
            out.samples[n] = Sample(model.amplifyReal(in->samples[n].real()) * 2.0 * std::cos(phase), 0.0);
        }
        log << "note: real-passband mixer: sum and difference products both appear; filter the unwanted one";
        return out;
    }

    bool inverted = false;
    out.centerFreqHz = outputFrequency(in->centerFreqHz, &inverted);
    for (std::size_t n = 0; n < out.samples.size(); ++n) {
        const Sample y = model.amplify(in->samples[n]);
        out.samples[n] = inverted ? std::conj(y) : y;
    }
    if (inverted) log << "note: LO above RF: output spectrum is mirrored (spectral inversion)";
    return out;
}

}  // namespace rf
