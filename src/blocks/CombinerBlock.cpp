#include "blocks/CombinerBlock.h"

#include <algorithm>
#include <limits>
#include <stdexcept>

#include "dsp/FrequencyResponse.h"
#include "dsp/Noise.h"
#include "dsp/Resample.h"

namespace rf {

CombinerBlock::CombinerBlock(int id) : Block(id) {
    addParameter(Parameter::number("ways", "Number of inputs", "", 2, 2, 8, 0));
    addParameter(Parameter::number("excessLossDb", "Excess loss (beyond 10 log N)", "dB", 0.3, 0.0, 20.0));
    addParameter(Parameter::number("returnLossDb", "Port return loss", "dB", 20.0, 0.0, 60.0));
}

double CombinerBlock::transmission() const {
    return dbToPowerRatio(-number("excessLossDb")) / number("ways");
}

QString CombinerBlock::summary() const {
    return QString("%1:1 combiner\n%2 dB per input")
        .arg(static_cast<int>(number("ways")))
        .arg(-10.0 * std::log10(transmission()), 0, 'f', 2);
}

std::vector<Signal> CombinerBlock::processPorts(const std::vector<const Signal*>& inputs, QStringList& log) const {
    std::vector<const Signal*> active;
    for (const Signal* s : inputs) {
        if (s) active.push_back(s);
    }
    if (active.empty()) throw std::runtime_error("no input connected");
    const Signal& first = *active.front();
    const double amplitude = std::sqrt(transmission());

    bool identical = true;
    for (const Signal* s : active) {
        if (s->isReal != first.isReal) throw std::runtime_error("cannot combine real passband and complex baseband signals");
        identical = identical && s->sampleRateHz == first.sampleRateHz && s->centerFreqHz == first.centerFreqHz &&
                    s->samples.size() == first.samples.size();
    }

    Signal out;
    if (identical) {  // fast path: same window, plain sum
        out = first;
        std::fill(out.samples.begin(), out.samples.end(), Sample{});
        for (const Signal* s : active) {
            for (std::size_t n = 0; n < out.samples.size(); ++n) out.samples[n] += amplitude * s->samples[n];
        }
    } else {
        // Common window: the union of all input windows; duration of the shortest input.
        double lo = std::numeric_limits<double>::infinity(), hi = -lo, maxRate = 0.0, duration = lo;
        for (const Signal* s : active) {
            lo = std::min(lo, s->centerFreqHz - s->sampleRateHz / 2.0);
            hi = std::max(hi, s->centerFreqHz + s->sampleRateHz / 2.0);
            maxRate = std::max(maxRate, s->sampleRateHz);
            duration = std::min(duration, static_cast<double>(s->samples.size()) / s->sampleRateHz);
        }
        const double outRate = first.isReal ? maxRate : hi - lo;
        const double outCenter = first.isReal ? 0.0 : 0.5 * (lo + hi);
        const double length = std::floor(duration * outRate);
        if (length < 1024.0) throw std::runtime_error("the inputs are too short to be combined");
        if (length > 16e6) {
            throw std::runtime_error(QString("the combined window is too large (%1 MHz wide); simulate the bands in separate cells "
                                             "or use the real passband representation")
                                         .arg(outRate / 1e6, 0, 'f', 0).toStdString());
        }
        const auto outLength = static_cast<std::size_t>(length);
        out.sampleRateHz = outRate;
        out.centerFreqHz = outCenter;
        out.isReal = first.isReal;
        out.samples.assign(outLength, Sample{});
        for (const Signal* s : active) {
            const Signal r = resampleAndShift(*s, outRate, outCenter, outLength);
            for (std::size_t n = 0; n < outLength; ++n) out.samples[n] += amplitude * r.samples[n];
        }
        log << QString("note: inputs differ in rate / centre frequency: combined window %1 MHz wide centred at %2 MHz")
                   .arg(outRate / 1e6, 0, 'f', 2).arg(outCenter / 1e6, 0, 'f', 2);
    }
    for (const Signal* s : active) out.noiseEnabled = out.noiseEnabled || s->noiseEnabled;
    if (out.noiseEnabled) addMissingNoise(out, active);
    return {out};
}

/// At 290 K the output of a passive combiner has a noise density of at least kT0. Each noisy input brings its
/// share, T kT0, in its own window only. This adds the rest: the noise of the loss, of the inputs that are not
/// connected or carry no noise, and of the frequencies outside the window of an input.
void CombinerBlock::addMissingNoise(Signal& out, const std::vector<const Signal*>& inputs) const {
    const double t = transmission();
    auto missing = [&](double f) {
        double share = 1.0;
        for (const Signal* s : inputs) {
            const double half = s->sampleRateHz / 2.0;
            if (s->noiseEnabled && std::abs(f - s->centerFreqHz) <= half) share -= t;
        }
        return std::max(share, 0.0);
    };
    Signal noise = out;
    std::fill(noise.samples.begin(), noise.samples.end(), Sample{});
    addThermalNoise(noise, kT0, 7919u * static_cast<unsigned>(id()) + 43u);
    const bool sameWindow = std::all_of(inputs.begin(), inputs.end(), [&](const Signal* s) {
        return s->sampleRateHz == out.sampleRateHz && s->centerFreqHz == out.centerFreqHz;
    });
    if (sameWindow) {
        const double amplitude = std::sqrt(missing(out.centerFreqHz));
        for (Sample& x : noise.samples) x *= amplitude;
    } else {
        noise = applyAmplitudeResponse(noise, [&](double f) { return std::sqrt(missing(f)); });
    }
    for (std::size_t n = 0; n < out.samples.size(); ++n) out.samples[n] += noise.samples[n];
}

TwoPort CombinerBlock::modelTwoPort(double) const {
    TwoPort t;
    t.s21 = t.s12 = std::sqrt(transmission());
    t.s11 = t.s22 = dbToAmplitudeRatio(-number("returnLossDb"));
    return t;
}

}  // namespace rf
