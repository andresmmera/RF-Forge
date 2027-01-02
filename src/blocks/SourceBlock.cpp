#include "blocks/SourceBlock.h"

#include <random>
#include <set>
#include <stdexcept>

#include <QFile>

#include "dsp/Fft.h"
#include "dsp/Noise.h"
#include "dsp/OfdmGenerator.h"

namespace rf {
namespace {
const char* const kModeOfdm = "LTE/NR-like OFDM";
const char* const kModeTwoTone = "Two-tone";
const char* const kModeMultitone = "Multitone";
const char* const kModeFile = "IQ file (cf32)";
}  // namespace

SourceBlock::SourceBlock(int id) : Block(id) {
    addParameter(Parameter::choice("mode", "Signal type",
                                   {kModeOfdm, kModeTwoTone, kModeMultitone, kModeFile}, kModeOfdm));
    addParameter(Parameter::number("centerMHz", "Center frequency", "MHz", 2140.0, 0.0, 100000.0));
    addParameter(Parameter::choice("thermalNoise", "Source thermal noise (290 K)", {"Off", "On"}, "On"));

    // OFDM
    addParameter(Parameter::choice("preset", "Waveform", OfdmPresets::names(), "LTE 20 MHz"));
    addParameter(Parameter::choice("qam", "Modulation", {"4", "16", "64", "256"}, "64"));
    addParameter(Parameter::choice("oversampling", "Oversampling", {"1", "2", "4", "8"}, "4"));
    addParameter(Parameter::number("symbols", "OFDM symbols", "", 50, 1, 2000, 0));
    addParameter(Parameter::number("powerDbm", "Channel power", "dBm", -10.0, -150.0, 60.0));

    // Two-tone
    addParameter(Parameter::number("tonePowerDbm", "Power per tone", "dBm", -20.0, -150.0, 60.0));
    addParameter(Parameter::number("toneSpacingMHz", "Tone spacing", "MHz", 1.0, 0.001, 1000.0, 4));
    addParameter(Parameter::number("sampleRateMHz", "Sample rate", "MHz", 30.72, 0.01, 10000.0, 4));
    addParameter(Parameter::number("numSamples", "Samples", "", 262144, 1024, 8000000, 0));

    // Multitone (also uses tonePowerDbm, toneSpacingMHz, sampleRateMHz, numSamples)
    addParameter(Parameter::number("toneCount", "Number of tones", "", 8, 2, 1024, 0));
    addParameter(Parameter::choice("phases", "Tone phases", {"Random", "Aligned"}, "Random"));
    addParameter(Parameter::number("notchTone", "Notched tone (0 = none)", "", 0, 0, 1024, 0));
    addParameter(Parameter::choice("representation", "Signal representation",
                                   {"Complex baseband", "Real passband (wideband)"}, "Complex baseband"));

    // IQ file
    addParameter(Parameter::filePath("file", "IQ file (float32 I/Q)"));
    addParameter(Parameter::number("fileSampleRateMHz", "File sample rate", "MHz", 30.72, 0.01, 2000.0, 4));
    addParameter(Parameter::number("maxSamples", "Max samples", "", 1000000, 1024, 50000000, 0));
}

SourceBlock::Mode SourceBlock::mode() const {
    const QString m = text("mode");
    if (m == kModeTwoTone) return Mode::TwoTone;
    if (m == kModeMultitone) return Mode::Multitone;
    if (m == kModeFile) return Mode::File;
    return Mode::Ofdm;
}

bool SourceBlock::isParameterVisible(const QString& key) const {
    static const QStringList common = {"mode", "centerMHz", "thermalNoise"};
    static const QStringList ofdm = {"preset", "qam", "oversampling", "symbols", "powerDbm"};
    static const QStringList tone = {"tonePowerDbm", "toneSpacingMHz", "sampleRateMHz", "numSamples"};
    static const QStringList multi = {"toneCount", "phases", "notchTone", "representation", "tonePowerDbm",
                                      "toneSpacingMHz", "sampleRateMHz", "numSamples"};
    static const QStringList file = {"file", "fileSampleRateMHz", "maxSamples", "powerDbm"};
    if (common.contains(key)) return true;
    switch (mode()) {
        case Mode::Ofdm: return ofdm.contains(key);
        case Mode::TwoTone: return tone.contains(key);
        case Mode::Multitone: return multi.contains(key);
        case Mode::File: return file.contains(key);
    }
    return true;
}

QString SourceBlock::summary() const {
    const QString fc = QString("%1 MHz").arg(number("centerMHz"), 0, 'g', 8);
    switch (mode()) {
        case Mode::Ofdm:
            return QString("%1, %2\n%3 dBm").arg(text("preset"), fc).arg(number("powerDbm"), 0, 'f', 1);
        case Mode::TwoTone:
            return QString("2 tones, %1\n%2 dBm each").arg(fc).arg(number("tonePowerDbm"), 0, 'f', 1);
        case Mode::Multitone:
            return QString("%1 tones, %2\n%3 dBm each")
                .arg(static_cast<int>(number("toneCount")))
                .arg(fc)
                .arg(number("tonePowerDbm"), 0, 'f', 1) +
                   (isRealPassband() ? " (real)" : "");
        case Mode::File:
            return QString("IQ file, %1\n%2 dBm").arg(fc).arg(number("powerDbm"), 0, 'f', 1);
    }
    return QString();
}

Signal SourceBlock::process(const Signal*, QStringList&) const {
    Signal s = waveform();
    addSourceNoise(s);
    return s;
}

Signal SourceBlock::waveform() const {
    switch (mode()) {
        case Mode::TwoTone: return makeTwoTone();
        case Mode::Multitone: return makeMultitone();
        case Mode::File: return makeFromFile();
        case Mode::Ofdm: break;
    }
    return makeOfdm();
}

void SourceBlock::addSourceNoise(Signal& s) const {
    if (text("thermalNoise") != "On") return;  // the source impedance at 290 K: -174 dBm/Hz over the window
    addThermalNoise(s, kT0, 1000u + static_cast<unsigned>(id()));
    s.noiseEnabled = true;
}

OfdmConfig SourceBlock::ofdmConfig() const {
    OfdmConfig cfg = OfdmPresets::byName(text("preset"));
    cfg.qamOrder = text("qam").toInt();
    cfg.oversampling = text("oversampling").toInt();
    cfg.symbolCount = static_cast<int>(number("symbols"));
    cfg.seed = static_cast<unsigned>(id());  // every source carries different data
    return cfg;
}

Signal SourceBlock::makeOfdm() const {
    return generateOfdm(ofdmConfig(), number("centerMHz") * 1e6, number("powerDbm"));
}

/// Two equal tones at fc -/+ spacing/2. Each tone's envelope amplitude is
/// sqrt(P), matching the two-tone derivation in AmplifierModel.h.
Signal SourceBlock::makeTwoTone() const {
    Signal s;
    s.sampleRateHz = number("sampleRateMHz") * 1e6;
    s.centerFreqHz = number("centerMHz") * 1e6;
    const double halfSpacing = number("toneSpacingMHz") * 1e6 / 2.0;
    if (halfSpacing >= s.sampleRateHz / 2.0) {
        throw std::invalid_argument("tone spacing exceeds the sample rate");
    }
    const double amplitude = std::sqrt(dbmToWatts(number("tonePowerDbm")));
    const auto count = static_cast<std::size_t>(number("numSamples"));
    s.samples.resize(count);
    for (std::size_t n = 0; n < count; ++n) {
        const double t = static_cast<double>(n) / s.sampleRateHz;
        s.samples[n] = amplitude * (std::polar(1.0, 2.0 * kPi * halfSpacing * t) +
                                    std::polar(1.0, -2.0 * kPi * halfSpacing * t));
    }
    return s;
}

/// N equally spaced tones centred on `centerMHz`, each with the same power;
/// optionally one tone is left out (a "notch", as used in noise-power-ratio and
/// CTB/CSO tests).
///
/// Tones are synthesised with an inverse FFT, so each one is snapped to the
/// nearest bin of the generation grid (fs / samples, typically ~100 Hz). The
/// waveform is then exactly periodic: no spectral leakage, and the total
/// power is exactly N * tone power. Sample count is rounded up to a power of 2.
///
/// Two representations:
///  * Complex baseband: tones at centre +/- offsets, signal centre = centerMHz.
///  * Real passband (wideband): the real RF waveform at absolute frequencies,
///    signal centre = 0. Needs fs > 2 * highest tone. Use it for CATV-like
///    loads where CSO / IM2 must be exact (see AmplifierModel.h).
Signal SourceBlock::makeMultitone() const {
    const int count = static_cast<int>(number("toneCount"));
    const int notch = static_cast<int>(number("notchTone"));
    const bool randomPhases = text("phases") == "Random";
    const bool real = isRealPassband();

    Signal s;
    s.sampleRateHz = number("sampleRateMHz") * 1e6;
    s.isReal = real;
    s.centerFreqHz = real ? 0.0 : number("centerMHz") * 1e6;
    const double combCenter = number("centerMHz") * 1e6;  // centre of the carrier comb
    const std::size_t n = nextPowerOfTwo(static_cast<std::size_t>(number("numSamples")));
    const double binWidth = s.sampleRateHz / static_cast<double>(n);
    const double spacing = number("toneSpacingMHz") * 1e6;

    const double halfSpan = (count - 1) / 2.0 * spacing;
    if (real) {
        if (combCenter + halfSpan >= s.sampleRateHz / 2.0) {
            throw std::invalid_argument("highest tone is above fs/2; raise the sample rate (fs > 2 x highest frequency)");
        }
        if (combCenter - halfSpan <= 0.0) {
            throw std::invalid_argument("lowest tone must be above 0 Hz; raise the centre frequency or reduce the span");
        }
    } else if (halfSpan >= s.sampleRateHz / 2.0) {
        throw std::invalid_argument("tones extend beyond the sample rate (Nyquist); "
                                    "reduce spacing/count or raise the sample rate");
    }

    const double amplitude = std::sqrt(dbmToWatts(number("tonePowerDbm")));  // sqrt(power) of one tone
    std::mt19937 rng(static_cast<unsigned>(id()));  // per-block seed: reproducible, different for each source
    std::uniform_real_distribution<double> randomPhase(0.0, 2.0 * kPi);
    std::set<long> usedBins;
    std::vector<Sample> bins(n);
    for (int i = 1; i <= count; ++i) {
        const double r = randomPhase(rng);  // drawn for every tone so notching keeps the others' phases
        if (i == notch) continue;
        const double offset = (i - (count + 1) / 2.0) * spacing;
        const long k = std::lround((real ? combCenter + offset : offset) / binWidth);
        if (!usedBins.insert(k).second) {
            throw std::invalid_argument("tone spacing is below the frequency resolution; "
                                        "increase the spacing or the number of samples");
        }
        const double phase = randomPhases ? r : 0.0;
        if (real) {
            // Real cosine of power A^2 has amplitude sqrt(2) A; ifft divides by n.
            const Sample x = std::polar(amplitude * static_cast<double>(n) / std::sqrt(2.0), phase);
            bins[static_cast<std::size_t>(k)] = x;
            bins[n - static_cast<std::size_t>(k)] = std::conj(x);
        } else {
            const std::size_t index = k >= 0 ? static_cast<std::size_t>(k) : n - static_cast<std::size_t>(-k);
            bins[index] = std::polar(amplitude * static_cast<double>(n), phase);  // ifft divides by n
        }
    }
    fft(bins, /*inverse=*/true);
    if (real) {
        for (Sample& x : bins) x = Sample(x.real(), 0.0);
    }
    s.samples = std::move(bins);
    return s;
}

/// Reads interleaved little-endian float32 I/Q (GNU Radio / SigMF "cf32_le")
/// and rescales it to the requested average power.
Signal SourceBlock::makeFromFile() const {
    QFile file(text("file"));
    if (!file.open(QIODevice::ReadOnly)) {
        throw std::runtime_error("cannot open IQ file: " + text("file").toStdString());
    }
    const qint64 maxBytes = static_cast<qint64>(number("maxSamples")) * 8;
    const QByteArray bytes = file.read(maxBytes);
    const auto count = static_cast<std::size_t>(bytes.size() / 8);
    if (count == 0) throw std::runtime_error("IQ file is empty");

    Signal s;
    s.sampleRateHz = number("fileSampleRateMHz") * 1e6;
    s.centerFreqHz = number("centerMHz") * 1e6;
    s.samples.resize(count);
    const float* raw = reinterpret_cast<const float*>(bytes.constData());
    for (std::size_t n = 0; n < count; ++n) s.samples[n] = Sample(raw[2 * n], raw[2 * n + 1]);

    const double measured = s.averagePowerWatts();
    if (measured <= 0.0) throw std::runtime_error("IQ file contains only zeros");
    const double scale = std::sqrt(dbmToWatts(number("powerDbm")) / measured);
    for (Sample& x : s.samples) x *= scale;
    return s;
}

}  // namespace rf
