#include "dsp/PhaseNoise.h"

#include <cmath>

#include "dsp/FrequencyResponse.h"
#include "dsp/Noise.h"

namespace rf {

double PhaseNoise::density(double f) const {
    const double loop2 = loopBandwidthHz * loopBandwidthHz;
    return dbToPowerRatio(dbcPerHzAt1MHz) * (loop2 + 1e12) / (loop2 + f * f);
}

/// The integral of L(f) over both sidebands: L(0) pi fL.
double PhaseNoise::rmsRadians() const { return std::sqrt(density(0.0) * kPi * loopBandwidthHz); }

std::vector<double> PhaseNoise::generate(std::size_t count, double sampleRateHz, unsigned seed) const {
    Signal white;
    white.isReal = true;
    white.sampleRateHz = sampleRateHz;
    white.samples.assign(count, Sample{});
    addThermalNoise(white, 2.0, seed);  // a real signal has half of the density on each side of 0 Hz: here 1 per Hz
    const Signal shaped = applyAmplitudeResponse(white, [this](double f) { return std::sqrt(density(f)); });
    std::vector<double> phase(count);
    for (std::size_t n = 0; n < count; ++n) phase[n] = shaped.samples[n].real();
    return phase;
}

}  // namespace rf
