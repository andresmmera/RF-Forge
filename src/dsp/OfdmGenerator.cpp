#include "dsp/OfdmGenerator.h"

#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

#include "dsp/Fft.h"

namespace rf {
namespace OfdmPresets {
namespace {

const std::vector<std::pair<QString, OfdmConfig>>& table() {
    auto make = [](int fft, int used, double scs, double cp = 144.0 / 2048.0) {
        OfdmConfig c;
        c.baseFftSize = fft;
        c.usedSubcarriers = used;
        c.subcarrierSpacingHz = scs;
        c.cyclicPrefixFraction = cp;
        return c;
    };
    static const std::vector<std::pair<QString, OfdmConfig>> presets = {
        {"LTE 5 MHz", make(512, 300, 15e3)},
        {"LTE 10 MHz", make(1024, 600, 15e3)},
        {"LTE 20 MHz", make(2048, 1200, 15e3)},
        {"NR 20 MHz (15 kHz SCS)", make(2048, 1272, 15e3)},
        {"NR 50 MHz (30 kHz SCS)", make(2048, 1596, 30e3)},
        {"NR 100 MHz (30 kHz SCS)", make(4096, 3276, 30e3)},
        {"NR 400 MHz (120 kHz SCS, FR2)", make(4096, 3168, 120e3)},
        {"Wi-Fi 20 MHz (802.11a/g/n)", make(64, 52, 312.5e3, 0.25)},
        {"Wi-Fi 80 MHz (802.11ac)", make(256, 242, 312.5e3, 0.25)},
        {"Wi-Fi 6 80 MHz (802.11ax)", make(1024, 980, 78.125e3, 1.0 / 16.0)},
        {"Wi-Fi 6 160 MHz (802.11ax)", make(2048, 1960, 78.125e3, 1.0 / 16.0)},
    };
    return presets;
}

}  // namespace

QStringList names() {
    QStringList list;
    for (const auto& p : table()) list << p.first;
    return list;
}

OfdmConfig byName(const QString& name) {
    for (const auto& p : table()) {
        if (p.first == name) return p.second;
    }
    return table().front().second;
}

}  // namespace OfdmPresets

std::vector<std::vector<Sample>> ofdmSymbols(const OfdmConfig& cfg) {
    // Square M-QAM with unit average power.
    const int levels = static_cast<int>(std::lround(std::sqrt(static_cast<double>(cfg.qamOrder))));
    const double norm = 1.0 / std::sqrt(2.0 * (cfg.qamOrder - 1) / 3.0);
    std::mt19937 rng(cfg.seed);
    std::uniform_int_distribution<int> pick(0, levels - 1);
    auto randomSymbol = [&]() {
        const int i = pick(rng);  // explicit order keeps output identical across compilers
        const int q = pick(rng);
        return Sample(2 * i - (levels - 1), 2 * q - (levels - 1)) * norm;
    };
    std::vector<std::vector<Sample>> symbols(static_cast<std::size_t>(cfg.symbolCount), std::vector<Sample>(static_cast<std::size_t>(cfg.usedSubcarriers)));
    for (auto& symbol : symbols) for (Sample& x : symbol) x = randomSymbol();
    return symbols;
}

Signal generateOfdm(const OfdmConfig& cfg, double centerFreqHz, double powerDbm) {
    const std::size_t n = static_cast<std::size_t>(cfg.baseFftSize) * cfg.oversampling;
    if (!isPowerOfTwo(n)) throw std::invalid_argument("OFDM FFT size must be a power of two");
    if (cfg.usedSubcarriers % 2 != 0 || cfg.usedSubcarriers >= cfg.baseFftSize) {
        throw std::invalid_argument("Invalid number of occupied subcarriers");
    }

    const std::size_t cyclicPrefix = static_cast<std::size_t>(static_cast<double>(n) * cfg.cyclicPrefixFraction);

    const std::vector<std::vector<Sample>> symbols = ofdmSymbols(cfg);
    Signal out;
    out.sampleRateHz = static_cast<double>(n) * cfg.subcarrierSpacingHz;
    out.centerFreqHz = centerFreqHz;
    out.samples.reserve(static_cast<std::size_t>(cfg.symbolCount) * (n + cyclicPrefix));

    std::vector<Sample> bins(n);
    for (int s = 0; s < cfg.symbolCount; ++s) {
        std::fill(bins.begin(), bins.end(), Sample{});
        // Subcarriers -K/2..-1 and +1..+K/2 (DC left empty, as in LTE).
        for (int k = 1; k <= cfg.usedSubcarriers / 2; ++k) {
            bins[static_cast<std::size_t>(k)] = symbols[static_cast<std::size_t>(s)][static_cast<std::size_t>(2 * k - 2)];
            bins[n - static_cast<std::size_t>(k)] = symbols[static_cast<std::size_t>(s)][static_cast<std::size_t>(2 * k - 1)];
        }
        fft(bins, /*inverse=*/true);
        out.samples.insert(out.samples.end(), bins.end() - static_cast<std::ptrdiff_t>(cyclicPrefix), bins.end());
        out.samples.insert(out.samples.end(), bins.begin(), bins.end());
    }

    // Scale to the requested average power.
    const double scale = std::sqrt(dbmToWatts(powerDbm) / out.averagePowerWatts());
    for (Sample& x : out.samples) x *= scale;
    return out;
}

}  // namespace rf
