#include "dsp/Resample.h"

#include <cmath>
#include <vector>

#include "core/Units.h"

namespace rf {
namespace {

constexpr int kHalfTaps = 16;
constexpr int kPhases = 256;

double besselI0(double x) {
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 40; ++k) {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
    }
    return sum;
}

/// Interpolation kernel table: row p holds the 2*kHalfTaps coefficients for fractional position p/kPhases.
const std::vector<double>& kernelTable() {
    static const std::vector<double> table = [] {
        const int taps = 2 * kHalfTaps;
        std::vector<double> t(static_cast<std::size_t>((kPhases + 1) * taps));
        const double beta = 8.0;
        for (int p = 0; p <= kPhases; ++p) {
            const double frac = static_cast<double>(p) / kPhases;
            double sum = 0.0;
            for (int k = -kHalfTaps + 1; k <= kHalfTaps; ++k) {
                const double tau = frac - k;  // distance from the interpolation point to sample k
                const double sinc = std::abs(tau) < 1e-12 ? 1.0 : std::sin(kPi * tau) / (kPi * tau);
                const double r = tau / kHalfTaps;
                const double window = std::abs(r) < 1.0 ? besselI0(beta * std::sqrt(1.0 - r * r)) / besselI0(beta) : 0.0;
                const double h = sinc * window;
                t[static_cast<std::size_t>(p * taps + (k + kHalfTaps - 1))] = h;
                sum += h;
            }
            for (int k = 0; k < taps; ++k) t[static_cast<std::size_t>(p * taps + k)] /= sum;  // unity DC gain
        }
        return t;
    }();
    return table;
}

}  // namespace

Signal resampleAndShift(const Signal& in, double outFs, double outCenter, std::size_t outLength) {
    Signal out;
    out.sampleRateHz = outFs;
    out.centerFreqHz = in.isReal ? 0.0 : outCenter;
    out.isReal = in.isReal;
    out.noiseEnabled = in.noiseEnabled;
    out.samples.assign(outLength, Sample{});

    const std::vector<double>& table = kernelTable();
    const int taps = 2 * kHalfTaps;
    const long n = static_cast<long>(in.samples.size());
    const double ratio = in.sampleRateHz / outFs;                     // input samples per output sample
    const double shift = in.isReal ? 0.0 : (in.centerFreqHz - outCenter) / outFs;  // cycles per output sample

    for (std::size_t m = 0; m < outLength; ++m) {
        const double u = static_cast<double>(m) * ratio;
        const long i0 = static_cast<long>(std::floor(u));
        const double position = (u - static_cast<double>(i0)) * kPhases;
        const int p0 = std::min(static_cast<int>(position), kPhases - 1);
        const double w = position - p0;
        const double* row0 = &table[static_cast<std::size_t>(p0 * taps)];
        const double* row1 = row0 + taps;

        Sample acc{};
        for (int k = 0; k < taps; ++k) {
            const long idx = i0 + k - kHalfTaps + 1;
            if (idx < 0 || idx >= n) continue;
            acc += in.samples[static_cast<std::size_t>(idx)] * ((1.0 - w) * row0[k] + w * row1[k]);
        }
        if (shift != 0.0) acc *= std::polar(1.0, 2.0 * kPi * std::fmod(shift * static_cast<double>(m), 1.0));
        out.samples[m] = in.isReal ? Sample(acc.real(), 0.0) : acc;
    }
    return out;
}

}  // namespace rf
