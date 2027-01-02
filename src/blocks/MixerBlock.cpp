#include "blocks/MixerBlock.h"

#include "dsp/AmplifierModel.h"
#include "dsp/Fft.h"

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
    addParameter(Parameter::number("phaseNoiseDbcHz", "LO phase noise at 1 MHz offset (-200: none)", "dBc/Hz", -200.0, -200.0, -60.0));
    addParameter(Parameter::number("loopBandwidthKHz", "LO loop bandwidth", "kHz", 100.0, 0.1, 10000.0));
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
        .arg(number("loMHz"), 0, 'g', 8)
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

/// Splits the spectrum at the LO frequency and maps f -> |f - f_LO|: the upper part is shifted
/// down, the lower part is conjugated (mirrored) and shifted up. The output window keeps the
/// sample rate; it is centred on the occupied range 0 ... max(f_hi - f_LO, f_LO - f_lo).
Signal MixerBlock::foldAroundLo(const Signal& x) const {
    const double lo = number("loMHz") * 1e6;
    const double fs = x.sampleRateHz, fc = x.centerFreqHz;
    const std::size_t count = x.samples.size();
    const std::size_t n = nextPowerOfTwo(count + 1024);

    std::vector<Sample> upper(n, Sample{}), lower(n, Sample{});
    {
        std::vector<Sample> spectrum(n, Sample{});
        std::copy(x.samples.begin(), x.samples.end(), spectrum.begin());
        fft(spectrum);
        const double binWidth = fs / static_cast<double>(n);
        for (std::size_t k = 0; k < n; ++k) {
            const double index = k < n / 2 ? static_cast<double>(k) : static_cast<double>(k) - static_cast<double>(n);
            ((fc + index * binWidth > lo) ? upper : lower)[k] = spectrum[k];
        }
    }
    fft(upper, /*inverse=*/true);
    fft(lower, /*inverse=*/true);

    const double highest = std::max(fc + fs / 2.0 - lo, lo - (fc - fs / 2.0));  // top of the folded range
    Signal out;
    out.sampleRateHz = fs;
    out.centerFreqHz = 0.5 * highest;
    out.noiseEnabled = x.noiseEnabled;
    out.samples.resize(count);
    const double shiftUp = (fc - lo - out.centerFreqHz) / fs;    // cycles per sample
    const double shiftLow = (lo - fc - out.centerFreqHz) / fs;
    for (std::size_t m = 0; m < count; ++m) {
        const double t = static_cast<double>(m);
        out.samples[m] = upper[m] * std::polar(1.0, 2.0 * kPi * std::fmod(shiftUp * t, 1.0)) +
                         std::conj(lower[m]) * std::polar(1.0, 2.0 * kPi * std::fmod(shiftLow * t, 1.0));
    }
    return out;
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

    std::vector<double> jitter;  // phase noise of the LO
    if (const PhaseNoise noise = phaseNoise(); noise.isOn() && in->phaseNoiseEnabled) {
        jitter = noise.generate(in->samples.size(), in->sampleRateHz, 7919u * static_cast<unsigned>(id()) + 53u);
        log << QString("LO phase error %1 degrees rms").arg(noise.rmsRadians() * 180.0 / kPi, 0, 'f', 2);
    }

    Signal out = *in;
    if (in->isReal) {
        const double step = number("loMHz") * 1e6 / in->sampleRateHz;
        for (std::size_t n = 0; n < out.samples.size(); ++n) {
            const double phase = 2.0 * kPi * std::fmod(step * static_cast<double>(n), 1.0) + (jitter.empty() ? 0.0 : jitter[n]);
            out.samples[n] = Sample(model.amplifyReal(in->samples[n].real()) * 2.0 * std::cos(phase), 0.0);
        }
        log << "note: real-passband mixer: sum and difference products both appear; filter the unwanted one";
        return out;
    }

    // The RF port is nonlinear: it acts on everything inside the window, wanted signal and interferers alike.
    for (std::size_t n = 0; n < out.samples.size(); ++n) out.samples[n] = model.amplify(in->samples[n]);
    for (std::size_t n = 0; n < jitter.size(); ++n) out.samples[n] *= std::polar(1.0, -jitter[n]);  // before the spectrum is folded or mirrored

    const double lo = number("loMHz") * 1e6;
    const bool windowContainsLo = lo > in->centerFreqHz - in->sampleRateHz / 2.0 && lo < in->centerFreqHz + in->sampleRateHz / 2.0;
    if (windowContainsLo && text("mode") != kSum) {
        log << "note: the LO lies inside the simulated window: components on both sides of it (RF and image) fold onto the IF";
        return foldAroundLo(out);
    }

    bool inverted = false;
    out.centerFreqHz = outputFrequency(in->centerFreqHz, &inverted);
    if (inverted) {
        for (Sample& y : out.samples) y = std::conj(y);
    }
    if (inverted) log << "note: LO above RF: output spectrum is mirrored (spectral inversion)";
    return out;
}

}  // namespace rf
