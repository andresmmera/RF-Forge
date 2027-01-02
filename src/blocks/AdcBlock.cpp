#include "blocks/AdcBlock.h"

#include <algorithm>
#include <stdexcept>

#include "dsp/Noise.h"
#include "dsp/Resample.h"

namespace rf {

AdcBlock::AdcBlock(int id) : Block(id) {
    addParameter(Parameter::number("bits", "Resolution", "bit", 10, 2, 24, 0));
    addParameter(Parameter::number("fullScaleDbm", "Full scale (CW power at clipping)", "dBm", 0.0, -100.0, 40.0));
    addParameter(Parameter::number("samplingRateMHz", "Sampling rate (0: not simulated)", "MS/s", 0.0, 0.0, 100000.0, 4));
}

QString AdcBlock::summary() const {
    const QString rate = samplingRateHz() > 0.0 ? QString(", %1 MS/s").arg(number("samplingRateMHz"), 0, 'g', 7) : QString();
    return QString("%1 bit%2\nfull scale %3 dBm")
        .arg(static_cast<int>(number("bits")))
        .arg(rate)
        .arg(number("fullScaleDbm"), 0, 'f', 1);
}

double AdcBlock::translatedFrequency(double f) const {
    const double fs = samplingRateHz();
    return fs > 0.0 ? std::abs(f - fs * std::round(f / fs)) : f;
}

double AdcBlock::noiseFigureDb(double) const {
    const double fs = samplingRateHz();
    if (fs <= 0.0) return 0.0;
    const double density = dbmToWatts(number("fullScaleDbm") - idealSqnrDb()) / (fs / 2.0);
    return 10.0 * std::log10(1.0 + density / kT0);
}

/// The signal at the instants n / Fs. There is no filter in front: what lies above Fs/2 folds back.
Signal AdcBlock::sample(const Signal& in, QStringList& log) const {
    const double fs = samplingRateHz();
    const double length = std::floor(static_cast<double>(in.samples.size()) * fs / in.sampleRateHz);
    if (length < 16.0) throw std::runtime_error("the signal is too short for this sampling rate");
    if (length > 16e6) throw std::runtime_error("the sampling rate is too high for a signal of this length");

    // Interpolates x(t) at n / Fs and turns it by exp(j 2 pi fc n / Fs): the analytic signal of the real waveform.
    Signal out = resampleAndShift(in, fs, 0.0, static_cast<std::size_t>(length));
    if (!in.isReal && in.centerFreqHz == 0.0) return out;
    if (!in.isReal) {
        out.isReal = true;
        for (Sample& x : out.samples) x = Sample(std::sqrt(2.0) * x.real(), 0.0);
        const double low = in.centerFreqHz - in.sampleRateHz / 2.0, high = in.centerFreqHz + in.sampleRateHz / 2.0;
        const double nyquist = fs / 2.0, zone = std::floor(in.centerFreqHz / nyquist);
        if (low >= zone * nyquist && high <= (zone + 1.0) * nyquist) {
            const double a = translatedFrequency(low), b = translatedFrequency(high);
            log << QString("%1 - %2 MHz appears at %3 - %4 MHz%5")
                       .arg(low / 1e6, 0, 'f', 2).arg(high / 1e6, 0, 'f', 2).arg(std::min(a, b) / 1e6, 0, 'f', 2).arg(std::max(a, b) / 1e6, 0, 'f', 2)
                       .arg(a > b ? ", mirrored" : "");
        } else {
            log << QString("note: the input covers %1 - %2 MHz, and all of it folds into 0 - %3 MHz (aliasing)")
                       .arg(low / 1e6, 0, 'f', 1).arg(high / 1e6, 0, 'f', 1).arg(nyquist / 1e6, 0, 'f', 1);
        }
    } else if (in.sampleRateHz > fs) {
        log << QString("note: everything above %1 MHz folds back (aliasing)").arg(fs / 2e6, 0, 'f', 2);
    }
    return out;
}

Signal AdcBlock::process(const Signal* input, QStringList& log) const {
    Signal out = samplingRateHz() > 0.0 ? sample(*input, log) : *input;
    const int bits = static_cast<int>(number("bits"));
    const double fullScalePower = dbmToWatts(number("fullScaleDbm"));
    // Component full scale: a CW of the full-scale power has envelope sqrt(P) (I/Q)
    // or peak sqrt(2 P) (real waveform).
    const double vfs = out.isReal ? std::sqrt(2.0 * fullScalePower) : std::sqrt(fullScalePower);
    const double step = 2.0 * vfs / std::pow(2.0, bits);
    const double limit = vfs - step / 2.0;

    std::size_t clipped = 0;
    auto quantize = [&](double v) {
        if (std::abs(v) > limit) ++clipped;
        const double q = step * (std::floor(v / step) + 0.5);  // mid-rise
        return std::clamp(q, -limit, limit);
    };
    for (Sample& x : out.samples) x = Sample(quantize(x.real()), out.isReal ? 0.0 : quantize(x.imag()));

    log << QString("ideal SQNR for a full-scale sine: %1 dB").arg(idealSqnrDb(), 0, 'f', 1);
    if (clipped > 0) {
        log << QString("warning: %1 samples clipped (%2 %%): reduce the level or raise the full scale")
                   .arg(clipped)
                   .arg(100.0 * static_cast<double>(clipped) / static_cast<double>(out.samples.size()), 0, 'f', 2);
    }
    return out;
}

}  // namespace rf
