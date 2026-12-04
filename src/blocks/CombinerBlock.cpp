#include "blocks/CombinerBlock.h"

#include <stdexcept>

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

std::vector<Signal> CombinerBlock::processPorts(const std::vector<const Signal*>& inputs, QStringList&) const {
    const Signal* reference = nullptr;
    for (const Signal* s : inputs) {
        if (s) { reference = s; break; }
    }
    if (!reference) throw std::runtime_error("no input connected");

    Signal out = *reference;
    std::fill(out.samples.begin(), out.samples.end(), Sample{});
    const double amplitude = std::sqrt(transmission());
    for (const Signal* s : inputs) {
        if (!s) continue;
        if (s->sampleRateHz != reference->sampleRateHz || s->centerFreqHz != reference->centerFreqHz ||
            s->isReal != reference->isReal || s->samples.size() != reference->samples.size()) {
            throw std::runtime_error("inputs differ in sample rate, centre frequency, length or representation");
        }
        for (std::size_t n = 0; n < out.samples.size(); ++n) out.samples[n] += amplitude * s->samples[n];
        out.noiseEnabled = out.noiseEnabled || s->noiseEnabled;
    }
    return {out};
}

TwoPort CombinerBlock::modelTwoPort(double) const {
    TwoPort t;
    t.s21 = t.s12 = std::sqrt(transmission());
    t.s11 = t.s22 = dbToAmplitudeRatio(-number("returnLossDb"));
    return t;
}

}  // namespace rf
