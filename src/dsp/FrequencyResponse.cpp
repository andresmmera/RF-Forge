#include "dsp/FrequencyResponse.h"

#include <algorithm>

#include "dsp/Fft.h"

namespace rf {

Signal applyComplexResponse(const Signal& input, const std::function<Complex(double)>& response) {
    const std::size_t count = input.samples.size();
    const std::size_t n = nextPowerOfTwo(count + 1024);

    std::vector<Sample> spectrum(n, Sample{});
    std::copy(input.samples.begin(), input.samples.end(), spectrum.begin());
    fft(spectrum);

    const double binWidth = input.sampleRateHz / static_cast<double>(n);
    for (std::size_t k = 0; k < n; ++k) {
        const double index = k < n / 2 ? static_cast<double>(k) : static_cast<double>(k) - static_cast<double>(n);
        const double f = input.centerFreqHz + index * binWidth;
        spectrum[k] *= (f >= 0.0) ? response(f) : std::conj(response(-f));
    }
    fft(spectrum, /*inverse=*/true);

    Signal out;
    out.sampleRateHz = input.sampleRateHz;
    out.centerFreqHz = input.centerFreqHz;
    out.isReal = input.isReal;
    out.noiseEnabled = input.noiseEnabled;
    out.samples.assign(spectrum.begin(), spectrum.begin() + static_cast<std::ptrdiff_t>(count));
    if (out.isReal) {
        for (Sample& x : out.samples) x = Sample(x.real(), 0.0);  // remove numerical imaginary residue
    }
    return out;
}

Signal applyAmplitudeResponse(const Signal& input, const std::function<double(double)>& amplitude) {
    return applyComplexResponse(input, [&](double f) { return Complex(amplitude(f), 0.0); });
}

}  // namespace rf
