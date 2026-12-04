#include "dsp/Noise.h"

#include <cmath>
#include <random>

namespace rf {

void addThermalNoise(Signal& signal, double density, unsigned seed) {
    if (density <= 0.0 || signal.sampleRateHz <= 0.0) return;
    std::mt19937_64 rng(0x9E3779B97F4A7C15ull ^ seed);
    std::normal_distribution<double> normal(0.0, 1.0);
    // Complex: power = 2 sigma^2 = density * fs.  Real: power = sigma^2 = density * fs / 2.
    const double sigma = std::sqrt(density * signal.sampleRateHz / 2.0);
    for (Sample& x : signal.samples) {
        const double i = sigma * normal(rng);
        const double q = signal.isReal ? 0.0 : sigma * normal(rng);
        x += Sample(i, q);
    }
}

}  // namespace rf
