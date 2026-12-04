#include "dsp/Spectrum.h"

#include <algorithm>

#include "dsp/Fft.h"

namespace rf {

Spectrum computeSpectrum(const Signal& signal, std::size_t fftSize) {
    Spectrum result;
    const std::size_t n = fftSize;
    if (signal.samples.empty() || !isPowerOfTwo(n) || signal.sampleRateHz <= 0.0) return result;

    // Hann window and its energy.
    std::vector<double> window(n);
    double windowEnergy = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        window[i] = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(n));
        windowEnergy += window[i] * window[i];
    }

    // Average |FFT|^2 over overlapping segments (one zero-padded segment if
    // the signal is shorter than the FFT).
    std::vector<double> accumulated(n, 0.0);
    std::vector<Sample> buffer(n);
    const std::size_t hop = n / 2;
    std::size_t segments = 0;
    const std::size_t count = signal.samples.size();
    for (std::size_t start = 0; segments == 0 || start + n <= count; start += hop) {
        for (std::size_t i = 0; i < n; ++i) {
            buffer[i] = (start + i < count) ? signal.samples[start + i] * window[i] : Sample{};
        }
        fft(buffer);
        for (std::size_t k = 0; k < n; ++k) accumulated[k] += std::norm(buffer[k]);
        ++segments;
    }

    // Scale to Watts per bin and reorder so frequency ascends (fftshift).
    const double scale = 1.0 / (static_cast<double>(segments) * static_cast<double>(n) * windowEnergy);
    result.binWidthHz = signal.sampleRateHz / static_cast<double>(n);
    result.centerHz = signal.isReal ? 0.0 : signal.centerFreqHz;

    if (signal.isReal) {  // single-sided: bins 0..n/2, mirror image folded in
        const std::size_t half = n / 2;
        result.freqHz.resize(half + 1);
        result.powerDbm.resize(half + 1);
        for (std::size_t k = 0; k <= half; ++k) {
            double p = accumulated[k];
            if (k > 0 && k < half) p += accumulated[n - k];
            result.freqHz[k] = static_cast<double>(k) * result.binWidthHz;
            result.powerDbm[k] = wattsToDbm(p * scale);
        }
        return result;
    }

    result.freqHz.resize(n);
    result.powerDbm.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
        const std::size_t k = (i + n / 2) % n;
        result.freqHz[i] = signal.centerFreqHz +
                           (static_cast<double>(i) - static_cast<double>(n / 2)) * result.binWidthHz;
        result.powerDbm[i] = wattsToDbm(accumulated[k] * scale);
    }
    return result;
}

std::size_t nearestBin(const Spectrum& s, double freqHz) {
    if (s.freqHz.empty() || s.binWidthHz <= 0.0) return 0;
    const double index = std::round((freqHz - s.freqHz.front()) / s.binWidthHz);
    return static_cast<std::size_t>(std::clamp(index, 0.0, static_cast<double>(s.freqHz.size() - 1)));
}

std::size_t peakBin(const Spectrum& s) {
    if (s.powerDbm.empty()) return 0;
    return static_cast<std::size_t>(std::max_element(s.powerDbm.begin(), s.powerDbm.end()) -
                                    s.powerDbm.begin());
}

std::size_t nextPeakBin(const Spectrum& s, std::size_t from, bool toRight, double excursionDb) {
    const std::size_t n = s.powerDbm.size();
    if (n < 3 || from >= n) return from;
    const auto& p = s.powerDbm;
    double lowest = p[from];
    for (std::size_t i = from;;) {
        if (toRight) { if (++i >= n - 1) break; }
        else         { if (i <= 1) break; --i; }
        lowest = std::min(lowest, p[i]);
        const bool localMax = p[i] > p[i - 1] && p[i] >= p[i + 1];
        if (localMax && p[i] - lowest >= excursionDb) return i;
    }
    return from;
}

std::size_t valleyBin(const Spectrum& s) {
    if (s.powerDbm.empty()) return 0;
    return static_cast<std::size_t>(std::min_element(s.powerDbm.begin(), s.powerDbm.end()) -
                                    s.powerDbm.begin());
}

double bandPowerDbm(const Spectrum& s, double f1, double f2) {
    if (f1 > f2) std::swap(f1, f2);
    const double w = s.binWidthHz;
    if (w <= 0.0) return wattsToDbm(0.0);
    double watts = 0.0;
    for (std::size_t i = 0; i < s.freqHz.size(); ++i) {
        const double lo = std::max(s.freqHz[i] - w / 2.0, f1);
        const double hi = std::min(s.freqHz[i] + w / 2.0, f2);
        if (hi > lo) watts += dbmToWatts(s.powerDbm[i]) * (hi - lo) / w;
    }
    return wattsToDbm(watts);
}

}  // namespace rf
