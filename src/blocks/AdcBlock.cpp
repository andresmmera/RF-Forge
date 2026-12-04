#include "blocks/AdcBlock.h"

#include <algorithm>

namespace rf {

AdcBlock::AdcBlock(int id) : Block(id) {
    addParameter(Parameter::number("bits", "Resolution", "bit", 10, 2, 24, 0));
    addParameter(Parameter::number("fullScaleDbm", "Full scale (CW power at clipping)", "dBm", 0.0, -100.0, 40.0));
}

QString AdcBlock::summary() const {
    return QString("%1 bit\nfull scale %2 dBm")
        .arg(static_cast<int>(number("bits")))
        .arg(number("fullScaleDbm"), 0, 'f', 1);
}

Signal AdcBlock::process(const Signal* input, QStringList& log) const {
    const int bits = static_cast<int>(number("bits"));
    const double fullScalePower = dbmToWatts(number("fullScaleDbm"));
    // Component full scale: a CW of the full-scale power has envelope sqrt(P) (I/Q)
    // or peak sqrt(2 P) (real waveform).
    const double vfs = input->isReal ? std::sqrt(2.0 * fullScalePower) : std::sqrt(fullScalePower);
    const double step = 2.0 * vfs / std::pow(2.0, bits);
    const double limit = vfs - step / 2.0;

    std::size_t clipped = 0;
    auto quantize = [&](double v) {
        if (std::abs(v) > limit) ++clipped;
        const double q = step * (std::floor(v / step) + 0.5);  // mid-rise
        return std::clamp(q, -limit, limit);
    };
    Signal out = *input;
    for (Sample& x : out.samples) x = Sample(quantize(x.real()), input->isReal ? 0.0 : quantize(x.imag()));

    log << QString("ideal SQNR for a full-scale sine: %1 dB").arg(6.02 * bits + 1.76, 0, 'f', 1);
    if (clipped > 0) {
        log << QString("warning: %1 samples clipped (%2 %%): reduce the level or raise the full scale")
                   .arg(clipped)
                   .arg(100.0 * static_cast<double>(clipped) / static_cast<double>(input->samples.size()), 0, 'f', 2);
    }
    return out;
}

}  // namespace rf
