#include "dsp/AmplifierModel.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace rf {

AmplifierModel::AmplifierModel(const Specs& specs) : specs_(specs) {
    gain_ = dbToAmplitudeRatio(specs.gainDb);

    // Output-referred datasheet values -> input-referred powers in Watts.
    const double iip3 = dbmToWatts(specs.outputIp3Dbm - specs.gainDb);
    const double ip1dB = dbmToWatts(specs.outputP1dBDbm - specs.gainDb + 1.0);
    const double iip2 = dbmToWatts(specs.outputIp2Dbm - specs.gainDb);

    c3_ = -1.0 / iip3;
    // Require (1 + c3*P + c5*P^2) = 10^(-1/20) at P = ip1dB.
    const double target = dbToAmplitudeRatio(-1.0);
    c5_ = (target - 1.0 - c3_ * ip1dB) / (ip1dB * ip1dB);
    a2_ = 1.0 / std::sqrt(2.0 * iip2);

    computeSaturation();

    b2_ = a2_;
    b3_ = 2.0 / 3.0 * c3_;
    b5_ = 2.0 / 5.0 * c5_;
    computeRealSaturation();
}

/// Finds where the output amplitude h(a) = a(1 + c3 a^2 + c5 a^4) peaks:
/// h'(a) = 1 + 3 c3 a^2 + 5 c5 a^4 = 0, a quadratic in u = a^2.
void AmplifierModel::computeSaturation() {
    hasSaturation_ = false;
    double u = -1.0;  // smallest positive root = first maximum (h'(0) = 1 > 0)

    if (std::abs(c5_) < 1e-30) {
        if (c3_ < 0.0) u = -1.0 / (3.0 * c3_);
    } else {
        const double a = 5.0 * c5_, b = 3.0 * c3_, c = 1.0;
        const double disc = b * b - 4.0 * a * c;
        if (disc >= 0.0) {
            const double root = std::sqrt(disc);
            for (double candidate : {(-b - root) / (2.0 * a), (-b + root) / (2.0 * a)}) {
                if (candidate > 0.0 && (u < 0.0 || candidate < u)) u = candidate;
            }
        }
    }
    if (u > 0.0) {
        saturationInput_ = std::sqrt(u);
        saturationOutput_ = saturationInput_ * (1.0 + c3_ * u + c5_ * u * u);
        hasSaturation_ = true;
    }
}

/// First point, going outwards on one side (side = +1 / -1), where the slope of
/// y(v) = v + b2 v^2 + b3 v^3 + b5 v^5 drops to zero. Found by scanning, then bisection.
void AmplifierModel::computeRealSaturation() {
    const double infinity = std::numeric_limits<double>::infinity();
    auto turningPoint = [&](double side) {
        auto slope = [&](double u) {
            const double u2 = u * u;
            return 1.0 + 2.0 * side * b2_ * u + 3.0 * b3_ * u2 + 5.0 * b5_ * u2 * u2;
        };
        const double scale = 1.0 / std::sqrt(3.0 * std::abs(b3_) + 1e-300);  // where the cubic alone peaks
        const double limit = 20.0 * scale, step = limit / 40000.0;
        for (double u = step; u < limit; u += step) {
            if (slope(u) > 0.0) continue;
            double lo = u - step, hi = u;
            for (int i = 0; i < 50; ++i) {
                const double mid = 0.5 * (lo + hi);
                (slope(mid) > 0.0 ? lo : hi) = mid;
            }
            return 0.5 * (lo + hi);
        }
        return infinity;
    };
    clipPositive_ = turningPoint(+1.0);
    clipNegative_ = turningPoint(-1.0);
}

double AmplifierModel::amplifyReal(double v) const {
    v = std::clamp(v, -clipNegative_, clipPositive_);  // hold the output flat past the turning points
    const double v2 = v * v;
    return gain_ * v * (1.0 + b2_ * v + b3_ * v2 + b5_ * v2 * v2);
}

Sample AmplifierModel::amplify(Sample x) const {
    const double a = std::abs(x);
    if (a == 0.0) return Sample{};
    double outAmplitude;
    if (hasSaturation_ && a >= saturationInput_) {
        outAmplitude = saturationOutput_;  // hard saturation, phase preserved
    } else {
        const double p = a * a;
        outAmplitude = a * (1.0 + c3_ * p + c5_ * p * p);
    }
    return x * (gain_ * outAmplitude / a);
}

double AmplifierModel::secondOrderProduct(Sample x) const { return gain_ * a2_ * std::norm(x); }

QString AmplifierModel::consistencyWarning() const {
    // A pure cubic gives OIP3 - OP1dB = 10.64 dB. Real amplifiers sit roughly in 8-15 dB.
    const double delta = specs_.outputIp3Dbm - specs_.outputP1dBDbm;
    if (delta < 6.0 || delta > 16.0) {
        return QString("OIP3 - OP1dB = %1 dB is unusual (typically 8-15 dB); "
                       "compression behaviour may be unrealistic.")
            .arg(delta, 0, 'f', 1);
    }
    return QString();
}

Signal amplifySignal(const Signal& in, const AmplifierModel& model, QStringList& log) {
    if (in.isReal) {  // wideband mode: the real polynomial produces CSO / IM2 exactly
        log << "note: real-passband model (even-order products such as CSO are included)";
        Signal out = in;
        for (Sample& x : out.samples) x = Sample(model.amplifyReal(x.real()), 0.0);
        return out;
    }

    // The IM2 / DC product lives at true frequency ~0 Hz, i.e. at baseband
    // offset -fc. It can only be shown if that offset is inside the simulated
    // bandwidth; otherwise it is outside the window and is dropped.
    const double fc = in.centerFreqHz;
    const double fs = in.sampleRateHz;
    const bool secondOrderVisible = std::abs(fc) < fs / 2.0;
    if (!secondOrderVisible) {
        log << "note: IM2/DC product lies outside the simulated bandwidth (not shown)";
    }
    const double phaseStep = -2.0 * kPi * fc / fs;

    Signal out;
    out.sampleRateHz = fs;
    out.centerFreqHz = fc;
    out.samples.resize(in.samples.size());
    for (std::size_t n = 0; n < in.samples.size(); ++n) {
        const Sample x = in.samples[n];
        Sample y = model.amplify(x);
        if (secondOrderVisible) {
            y += model.secondOrderProduct(x) * std::polar(1.0, phaseStep * static_cast<double>(n));
        }
        out.samples[n] = y;
    }
    return out;
}

}  // namespace rf
