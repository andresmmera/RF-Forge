#include "blocks/IqCombinerBlock.h"

#include <cmath>
#include <stdexcept>

namespace rf {

IqCombinerBlock::IqCombinerBlock(int id) : Block(id) {
    addParameter(Parameter::choice("removeDc", "Remove the DC offset", {"Off", "On"}, "Off"));
}

QString IqCombinerBlock::summary() const {
    return QString("I + jQ\nDC removal %1").arg(text("removeDc") == "On" ? "on" : "off");
}

StageSpec IqCombinerBlock::stageSpec(double centerFreqHz) const {
    StageSpec s = Block::stageSpec(centerFreqHz);
    s.noiseFoldingDb = -10.0 * std::log10(2.0);  // the two sides of the LO are separate again
    return s;
}

std::vector<Signal> IqCombinerBlock::processPorts(const std::vector<const Signal*>& inputs, QStringList& log) const {
    const Signal *i = inputs[0], *q = inputs[1];
    if (!i || !q) throw std::runtime_error("connect both I and Q");
    if (!i->isReal || !q->isReal) throw std::runtime_error("I and Q must be real signals, such as the outputs of a Quadrature Mixer");
    if (i->sampleRateHz != q->sampleRateHz || i->samples.size() != q->samples.size()) {
        throw std::runtime_error("I and Q must have the same sample rate and length");
    }
    Signal z;
    z.sampleRateHz = i->sampleRateHz;
    z.centerFreqHz = 0.0;
    z.samples.resize(i->samples.size());
    Sample mean{};
    for (std::size_t n = 0; n < z.samples.size(); ++n) {
        z.samples[n] = Sample(i->samples[n].real(), q->samples[n].real()) / std::sqrt(2.0);
        mean += z.samples[n];
    }
    if (!z.samples.empty()) mean /= static_cast<double>(z.samples.size());
    const bool remove = text("removeDc") == "On";
    if (remove) for (Sample& s : z.samples) s -= mean;
    log << QString("DC offset %1 dBm%2").arg(wattsToDbm(std::norm(mean)), 0, 'f', 1).arg(remove ? " (removed)" : "");
    return {z};
}

}  // namespace rf
