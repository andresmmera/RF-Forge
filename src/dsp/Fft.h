#pragma once
/// \file Fft.h
/// Minimal radix-2 FFT. Kept in-house so the project has no DSP dependency.

#include <cstddef>
#include <vector>

#include "core/Signal.h"

namespace rf {

/// True if n is a power of two.
bool isPowerOfTwo(std::size_t n);
/// Smallest power of two >= n.
std::size_t nextPowerOfTwo(std::size_t n);

/// In-place FFT. The inverse transform is scaled by 1/N.
/// \throws std::invalid_argument if the length is not a power of two.
void fft(std::vector<Sample>& data, bool inverse = false);

}  // namespace rf
