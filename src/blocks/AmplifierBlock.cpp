#include "blocks/AmplifierBlock.h"

#include "dsp/AmplifierModel.h"

namespace rf {

AmplifierBlock::AmplifierBlock(int id) : Block(id) {
    // All intercept/compression points are OUTPUT referred, as on datasheets.
    addParameter(Parameter::number("gainDb", "Gain", "dB", 20.0, -60.0, 100.0));
    addParameter(Parameter::number("op1dBDbm", "OP1dB", "dBm", 20.0, -50.0, 80.0));
    addParameter(Parameter::number("oip3Dbm", "OIP3", "dBm", 31.0, -50.0, 100.0));
    addParameter(Parameter::number("oip2Dbm", "OIP2", "dBm", 55.0, -50.0, 150.0));
    addParameter(Parameter::number("noiseFigureDb", "Noise figure", "dB", 3.0, 0.0, 40.0));

    // Small-signal data for the network analyzer only (no effect on the time-domain run).
    addParameter(Parameter::number("inputReturnLossDb", "Input return loss (S11)", "dB", 15.0, 0.0, 60.0));
    addParameter(Parameter::number("outputReturnLossDb", "Output return loss (S22)", "dB", 15.0, 0.0, 60.0));
    addParameter(Parameter::number("reverseIsolationDb", "Reverse isolation (S12)", "dB", 40.0, 0.0, 100.0));
}

QString AmplifierBlock::summary() const {
    return QString("G %1 dB, NF %2 dB\nOP1dB %3, OIP3 %4 dBm")
        .arg(number("gainDb"), 0, 'f', 1)
        .arg(number("noiseFigureDb"), 0, 'f', 1)
        .arg(number("op1dBDbm"), 0, 'f', 1)
        .arg(number("oip3Dbm"), 0, 'f', 1);
}

double AmplifierBlock::noiseFigureDb(double) const { return number("noiseFigureDb"); }

StageSpec AmplifierBlock::stageSpec(double centerFreqHz) const {
    StageSpec s = Block::stageSpec(centerFreqHz);  // gain from the model or the file
    s.noiseFigureDb = number("noiseFigureDb");
    s.oip3Dbm = number("oip3Dbm");
    s.op1dBDbm = number("op1dBDbm");
    return s;
}

/// Small-signal model: gain from the datasheet gain, reflections and reverse
/// leakage from the return-loss / isolation parameters (all real, zero delay).
TwoPort AmplifierBlock::modelTwoPort(double) const {
    TwoPort t;
    t.s21 = dbToAmplitudeRatio(number("gainDb"));
    t.s12 = dbToAmplitudeRatio(-number("reverseIsolationDb"));
    t.s11 = dbToAmplitudeRatio(-number("inputReturnLossDb"));
    t.s22 = dbToAmplitudeRatio(-number("outputReturnLossDb"));
    return t;
}

Signal AmplifierBlock::process(const Signal* input, QStringList& log) const {
    // With a Touchstone file the gain (and its flatness) come from |S21|; the
    // compression and intercept points still come from the datasheet numbers.
    double gainDb = number("gainDb");
    Signal shaped;
    const Signal* in = input;
    if (usesSParameterFile()) {
        shaped = shapeByFile(*input, &gainDb);
        in = &shaped;
    }
    const AmplifierModel model({gainDb, number("op1dBDbm"), number("oip3Dbm"), number("oip2Dbm")});
    if (const QString warning = model.consistencyWarning(); !warning.isEmpty()) log << warning;

    if (in->isReal) {  // wideband mode: the real polynomial produces CSO / IM2 exactly
        log << "note: real-passband model (even-order products such as CSO are included)";
        Signal out = *in;
        for (Sample& x : out.samples) x = Sample(model.amplifyReal(x.real()), 0.0);
        return out;
    }

    // The IM2 / DC product lives at true frequency ~0 Hz, i.e. at baseband
    // offset -fc. It can only be shown if that offset is inside the simulated
    // bandwidth; otherwise it is outside the window and is dropped.
    const double fc = in->centerFreqHz;
    const double fs = in->sampleRateHz;
    const bool secondOrderVisible = std::abs(fc) < fs / 2.0;
    if (!secondOrderVisible) {
        log << "note: IM2/DC product lies outside the simulated bandwidth (not shown)";
    }
    const double phaseStep = -2.0 * kPi * fc / fs;

    Signal out;
    out.sampleRateHz = fs;
    out.centerFreqHz = fc;
    out.samples.resize(in->samples.size());
    for (std::size_t n = 0; n < in->samples.size(); ++n) {
        const Sample x = in->samples[n];
        Sample y = model.amplify(x);
        if (secondOrderVisible) {
            y += model.secondOrderProduct(x) * std::polar(1.0, phaseStep * static_cast<double>(n));
        }
        out.samples[n] = y;
    }
    return out;
}

}  // namespace rf
