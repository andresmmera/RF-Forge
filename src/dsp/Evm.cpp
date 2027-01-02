#include "dsp/Evm.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "dsp/Fft.h"
#include "dsp/FrequencyResponse.h"
#include "dsp/Resample.h"

namespace rf {
namespace {

using Grid = std::vector<std::vector<Sample>>;  ///< [symbol][subcarrier]

/// Fits received = gain[subcarrier] * phase[symbol] * sent and returns the corrected points with their EVM.
EvmResult fit(const Grid& received, const Grid& sent) {
    const std::size_t symbols = sent.size(), carriers = sent.front().size();
    std::vector<Sample> gain(carriers), phase(symbols, Sample(1.0, 0.0));
    for (std::size_t k = 0; k < carriers; ++k) gain[k] = received[0][k] / sent[0][k];
    for (int pass = 0; pass < 4; ++pass) {
        for (std::size_t s = 0; s < symbols; ++s) {
            Sample sum{};
            for (std::size_t k = 0; k < carriers; ++k) sum += received[s][k] * std::conj(gain[k] * sent[s][k]);
            phase[s] = std::abs(sum) > 0.0 ? sum / std::abs(sum) : Sample(1.0, 0.0);
        }
        for (std::size_t k = 0; k < carriers; ++k) {
            Sample sum{};
            double power = 0.0;
            for (std::size_t s = 0; s < symbols; ++s) {
                sum += received[s][k] * std::conj(phase[s] * sent[s][k]);
                power += std::norm(sent[s][k]);
            }
            gain[k] = sum / power;
        }
    }
    EvmResult r;
    double error = 0.0, power = 0.0;
    const std::size_t stride = symbols * carriers / 4000 + 1;
    for (std::size_t s = 0, n = 0; s < symbols; ++s) {
        for (std::size_t k = 0; k < carriers; ++k, ++n) {
            const Sample point = std::abs(gain[k]) > 0.0 ? received[s][k] / (gain[k] * phase[s]) : Sample{};
            error += std::norm(point - sent[s][k]);
            power += std::norm(sent[s][k]);
            if (n % stride == 0) r.points.push_back(point);
        }
    }
    r.evm = std::sqrt(error / power * static_cast<double>(symbols) / static_cast<double>(symbols - 1));
    return r;
}

}  // namespace

double EvmResult::evmDb() const { return 20.0 * std::log10(std::max(evm, 1e-15)); }

EvmResult measureEvm(const Signal& in, double channelHz, const OfdmConfig& cfg) {
    const double spacing = cfg.subcarrierSpacingHz, halfBand = cfg.usedSubcarriers / 2 * spacing;
    const double low = in.isReal ? 0.0 : in.centerFreqHz - in.sampleRateHz / 2.0;
    const double high = in.isReal ? in.sampleRateHz / 2.0 : in.centerFreqHz + in.sampleRateHz / 2.0;
    if (channelHz - halfBand < low || channelHz + halfBand > high) throw std::runtime_error("the channel is outside the simulated window");

    // To complex baseband around the channel, and through a channel filter.
    Signal base = in;
    base.isReal = false;
    base.centerFreqHz = 0.0;
    const double step = (channelHz - (in.isReal ? 0.0 : in.centerFreqHz)) / in.sampleRateHz;
    const double scale = in.isReal ? std::sqrt(2.0) : 1.0;
    for (std::size_t n = 0; n < base.samples.size(); ++n) base.samples[n] *= std::polar(scale, -2.0 * kPi * std::fmod(step * static_cast<double>(n), 1.0));
    const double edge = halfBand + spacing, stop = 1.15 * halfBand + spacing;
    base = applyAmplitudeResponse(base, [&](double f) {
        f = std::abs(f);
        return f <= edge ? 1.0 : f >= stop ? 0.0 : 0.5 + 0.5 * std::cos(kPi * (f - edge) / (stop - edge));
    });

    // Two samples per subcarrier of the nominal FFT.
    const std::size_t n = 2 * static_cast<std::size_t>(cfg.baseFftSize);
    const double rate = static_cast<double>(n) * spacing;
    base = resampleAndShift(base, rate, 0.0, static_cast<std::size_t>(static_cast<double>(base.samples.size()) * rate / base.sampleRateHz + 0.5));
    const double sourceFft = static_cast<double>(cfg.baseFftSize) * cfg.oversampling;
    const double prefix = std::floor(sourceFft * cfg.cyclicPrefixFraction) * static_cast<double>(n) / sourceFft;  // as rounded by the source

    const Grid sent = ofdmSymbols(cfg);
    Grid used, direct, mirrored;
    std::vector<Sample> bins(n);
    const std::size_t half = static_cast<std::size_t>(cfg.usedSubcarriers / 2);
    for (std::size_t s = 0; s < sent.size(); ++s) {
        const auto start = static_cast<std::size_t>(std::lround(static_cast<double>(s) * (static_cast<double>(n) + prefix) + prefix / 2.0));
        if (start + n > base.samples.size()) break;
        std::copy_n(base.samples.begin() + static_cast<std::ptrdiff_t>(start), n, bins.begin());
        fft(bins);
        std::vector<Sample> a(2 * half), b(2 * half);
        for (std::size_t k = 1; k <= half; ++k) {  // the order of ofdmSymbols()
            a[2 * k - 2] = bins[k];
            a[2 * k - 1] = bins[n - k];
            b[2 * k - 2] = std::conj(bins[n - k]);
            b[2 * k - 1] = std::conj(bins[k]);
        }
        used.push_back(sent[s]);
        direct.push_back(std::move(a));
        mirrored.push_back(std::move(b));
    }
    if (used.size() < 3) throw std::runtime_error("the signal has too few OFDM symbols");
    EvmResult r = fit(direct, used), m = fit(mirrored, used);
    if (m.evm < r.evm) r = std::move(m);
    r.qamOrder = cfg.qamOrder;
    return r;
}

}  // namespace rf
