#include "dsp/Fft.h"

#include <stdexcept>

namespace rf {

bool isPowerOfTwo(std::size_t n) { return n != 0 && (n & (n - 1)) == 0; }

std::size_t nextPowerOfTwo(std::size_t n) {
    std::size_t p = 1;
    while (p < n) p <<= 1;
    return p;
}

void fft(std::vector<Sample>& x, bool inverse) {
    const std::size_t n = x.size();
    if (!isPowerOfTwo(n)) throw std::invalid_argument("fft: length must be a power of two");

    // Bit-reversal permutation.
    for (std::size_t i = 1, j = 0; i < n; ++i) {
        std::size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(x[i], x[j]);
    }

    // Twiddle factors exp(-/+ j 2 pi k / n), computed directly for accuracy.
    const double sign = inverse ? 1.0 : -1.0;
    std::vector<Sample> twiddle(n / 2);
    for (std::size_t k = 0; k < n / 2; ++k) {
        twiddle[k] = std::polar(1.0, sign * 2.0 * kPi * static_cast<double>(k) / static_cast<double>(n));
    }

    // Iterative Cooley-Tukey butterflies.
    for (std::size_t len = 2; len <= n; len <<= 1) {
        const std::size_t half = len / 2;
        const std::size_t step = n / len;
        for (std::size_t i = 0; i < n; i += len) {
            for (std::size_t k = 0; k < half; ++k) {
                const Sample u = x[i + k];
                const Sample v = x[i + k + half] * twiddle[k * step];
                x[i + k] = u + v;
                x[i + k + half] = u - v;
            }
        }
    }

    if (inverse) {
        const double scale = 1.0 / static_cast<double>(n);
        for (Sample& s : x) s *= scale;
    }
}

}  // namespace rf
