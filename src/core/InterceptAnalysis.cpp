#include "core/InterceptAnalysis.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "core/NetworkAnalysis.h"
#include "core/Units.h"

namespace rf {
namespace {

/// Two tones at center -/+ spacing / 2, as an envelope or as a real waveform.
Signal twoTones(double center, double spacing, double powerDbm, double sampleRate, std::size_t count, bool real) {
    Signal s;
    s.sampleRateHz = sampleRate;
    s.centerFreqHz = real ? 0.0 : center;
    s.isReal = real;
    s.phaseNoiseEnabled = false;  // it would hide the products
    s.samples.resize(count);
    const double amplitude = std::sqrt(dbmToWatts(powerDbm));
    auto phase = [&](double f, std::size_t n) { return 2.0 * kPi * std::fmod(f / sampleRate * static_cast<double>(n), 1.0); };
    for (std::size_t n = 0; n < count; ++n) {
        if (real) s.samples[n] = std::sqrt(2.0) * amplitude * (std::cos(phase(center - spacing / 2.0, n)) + std::cos(phase(center + spacing / 2.0, n)));
        else s.samples[n] = 2.0 * amplitude * std::cos(phase(spacing / 2.0, n));
    }
    return s;
}

/// Sends a signal through the device. Inputs and outputs that are not on the path end in matched loads.
Signal throughDevice(const DevicePath& path, Signal signal, QStringList& log) {
    for (const DevicePath::Hop& h : path.hops) {
        std::vector<const Signal*> inputs(static_cast<std::size_t>(h.block->inputCount()), nullptr);
        inputs[static_cast<std::size_t>(h.inPort)] = &signal;
        QStringList blockLog;
        std::vector<Signal> outputs = h.block->run(inputs, blockLog);
        for (const QString& line : blockLog.filter("warning")) log << h.block->name() + ": " + line;
        signal = std::move(outputs.at(static_cast<std::size_t>(h.outPort)));
    }
    return signal;
}

/// A receiver tuned to single frequencies. It looks at the middle half of the signal, away from
/// the transients of the filters, through a Kaiser window (side lobes below -160 dB).
class Receiver {
public:
    explicit Receiver(const Signal& signal) : signal_(signal), first_(signal.samples.size() / 4), window_(signal.samples.size() / 2) {
        constexpr double beta = 22.0;
        auto i0 = [](double x) {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 60; ++k) {
                term *= x / (2.0 * k) * (x / (2.0 * k));
                sum += term;
            }
            return sum;
        };
        double total = 0.0;
        for (std::size_t n = 0; n < window_.size(); ++n) {
            const double r = 2.0 * (static_cast<double>(n) + 0.5) / static_cast<double>(window_.size()) - 1.0;
            window_[n] = i0(beta * std::sqrt(1.0 - r * r));
            total += window_[n];
        }
        for (double& w : window_) w /= total;
    }
    /// Power of the component at an absolute frequency, in dBm.
    double powerDbm(double f) const {
        const double step = (f - signal_.centerFreqHz) / signal_.sampleRateHz;
        Sample sum{};
        for (std::size_t n = 0; n < window_.size(); ++n) {
            sum += signal_.samples[first_ + n] * window_[n] * std::polar(1.0, -2.0 * kPi * std::fmod(step * static_cast<double>(n), 1.0));
        }
        return wattsToDbm(std::max((signal_.isReal ? 2.0 : 1.0) * std::norm(sum), 1e-60));
    }

private:
    const Signal& signal_;
    std::size_t first_;
    std::vector<double> window_;
};

/// Where a frequency at the input of the device appears at its output.
double outputFrequency(const DevicePath& path, double f) {
    for (const DevicePath::Hop& h : path.hops) f = h.block->translatedFrequency(f);
    return f;
}

constexpr double kRangeDb = 200.0;  ///< Products further below the tones are numerical residue.

/// Power of an intermodulation product, given by its frequency at the input; -infinity if it does not
/// stand out of what the receiver sees beside it.
double productDbm(const Receiver& receiver, const DevicePath& path, double f, double spacing, double toneDbm) {
    const double power = receiver.powerDbm(outputFrequency(path, f));
    const double beside = std::max(receiver.powerDbm(outputFrequency(path, f - spacing / 4.0)), receiver.powerDbm(outputFrequency(path, f + spacing / 4.0)));
    return power > beside + 10.0 && power > toneDbm - kRangeDb ? power : -std::numeric_limits<double>::infinity();
}

InterceptResult::Order makeOrder(int n, double f, double toneDbm, double product, double gainDb) {
    const double oip = toneDbm + (toneDbm - product) / (n - 1);
    return {n, f, product, oip, oip - gainDb};
}

/// Odd orders, with the envelope models.
InterceptResult measureOddOrders(const DevicePath& path, double center, double spacing, double inputDbm, QStringList& log) {
    const Signal out = throughDevice(path, twoTones(center, spacing, inputDbm, 64.0 * spacing, 16384, false), log);
    const Receiver receiver(out);
    InterceptResult r;
    r.inputDbm = inputDbm;
    r.outputDbm = 0.5 * (receiver.powerDbm(outputFrequency(path, center - spacing / 2.0)) + receiver.powerDbm(outputFrequency(path, center + spacing / 2.0)));
    r.gainDb = r.outputDbm - inputDbm;
    for (int n : {3, 5, 7}) {
        const double low = center - n * spacing / 2.0, high = center + n * spacing / 2.0;
        const double lowDbm = productDbm(receiver, path, low, spacing, r.outputDbm), highDbm = productDbm(receiver, path, high, spacing, r.outputDbm);
        if (std::max(lowDbm, highDbm) < -1e9) continue;
        r.orders.push_back(makeOrder(n, outputFrequency(path, highDbm >= lowDbm ? high : low), r.outputDbm, std::max(lowDbm, highDbm), r.gainDb));
    }
    return r;
}

/// The odd orders at other input powers. Second-order products would need a long real waveform for every point.
void measureCurves(const DevicePath& path, double center, double spacing, InterceptResult& r) {
    constexpr int kPoints = 30;
    const double start = r.inputDbm - 20.0, stop = std::max(r.inputDbm, r.order(3) ? r.order(3)->iipDbm : r.inputDbm + 20.0);
    const double step = std::max(1.0, std::ceil((stop - start) / kPoints));
    QStringList ignored;
    for (int n : {1, 3, 5, 7}) r.curves.push_back({n, {}, {}});
    for (double input = start; input <= stop + 1e-9; input += step) {
        const InterceptResult point = measureOddOrders(path, center, spacing, input, ignored);
        for (InterceptResult::Curve& c : r.curves) {
            const auto* order = point.order(c.n);
            if (c.n != 1 && !order) continue;
            if (!c.inputDbm.empty() && input - c.inputDbm.back() > 1.5 * step) {  // a product can vanish at one level: keep what follows
                c.inputDbm.clear();
                c.outputDbm.clear();
            }
            c.inputDbm.push_back(input);
            c.outputDbm.push_back(c.n == 1 ? point.outputDbm : order->productDbm);
        }
    }
}

/// Second order, with the real waveform. Adds the order to the result if its product can be measured.
void measureSecondOrder(const DevicePath& path, double center, double spacing, InterceptResult& r, QStringList& log) {
    const bool mixer = std::any_of(path.hops.begin(), path.hops.end(), [](const DevicePath::Hop& h) {
        return h.block->kind() == Block::Kind::Mixer || h.block->kind() == Block::Kind::QuadratureMixer;
    });
    if (mixer) {
        log << "note: OIP2 is not measured through a mixer";
        return;
    }
    // Not a multiple of the tone frequency, so that higher harmonics do not alias onto the product.
    const double rate = 8.37 * center, count = std::floor(64.0 / spacing * rate);
    if (count > 8e6) {
        log << QString("note: for OIP2 use a tone spacing of at least %1 MHz").arg(std::ceil(64.0 * rate / 8e6 / 1e3) / 1e3);
        return;
    }
    QStringList ignored;  // the same warnings as with the envelope
    const Signal out = throughDevice(path, twoTones(center, spacing, r.inputDbm, rate, static_cast<std::size_t>(count), true), ignored);
    const Receiver receiver(out);
    const double tone = 0.5 * (receiver.powerDbm(outputFrequency(path, center - spacing / 2.0)) + receiver.powerDbm(outputFrequency(path, center + spacing / 2.0)));
    const double product = productDbm(receiver, path, 2.0 * center, spacing, tone);
    if (std::isfinite(product)) r.orders.insert(r.orders.begin(), makeOrder(2, outputFrequency(path, 2.0 * center), tone, product, tone - r.inputDbm));
}

/// Throws if a frequency conversion puts two of the tones and products on top of each other.
void checkOverlap(const DevicePath& path, double center, double spacing) {
    std::vector<double> f;
    for (int n : {-7, -5, -3, -1, 1, 3, 5, 7}) f.push_back(outputFrequency(path, center + n * spacing / 2.0));
    std::sort(f.begin(), f.end());
    for (std::size_t i = 1; i < f.size(); ++i) {
        if (f[i] - f[i - 1] < 0.45 * spacing) {
            throw std::runtime_error("the tones and their products fold on top of each other after a frequency conversion; move the center frequency");
        }
    }
}

QString dbm(double v) { return QString::number(v, 'f', 2); }

}  // namespace

const InterceptResult::Order* InterceptResult::order(int n) const {
    for (const Order& o : orders) if (o.n == n) return &o;
    return nullptr;
}

QString InterceptResult::reading() const {
    auto value = [&](int n) { return QString("OIP%1 %2").arg(n).arg(order(n) ? QString::number(order(n)->oipDbm, 'f', 1) : QString("—")); };
    return value(2) + "   " + value(3) + " dBm\n" + value(5) + "   " + value(7) + " dBm";
}

InterceptAnalysisResult runInterceptAnalysis(const Circuit& circuit) {
    InterceptAnalysisResult result;
    for (const auto& meter : circuit.blocks()) {
        if (meter->kind() != Block::Kind::InterceptMeter) continue;
        const QString prefix = meter->name() + ": ";
        try {
            const DevicePath path = findDevicePath(circuit, meter->id());
            result.log << prefix + "DUT = " + path.description();
            const double center = meter->number("centerMHz") * 1e6, spacing = meter->number("toneSpacingMHz") * 1e6;
            const double input = meter->number("inputPowerDbm");
            if (center < 4.0 * spacing) throw std::runtime_error("the center frequency must be at least four times the tone spacing");
            checkOverlap(path, center, spacing);

            QStringList notes;
            InterceptResult r = measureOddOrders(path, center, spacing, input, notes);
            measureSecondOrder(path, center, spacing, r, notes);
            measureCurves(path, center, spacing, r);
            r.meterId = meter->id();
            r.meterName = meter->name();
            result.log << prefix + QString("two tones of %1 dBm at the input, %2 dBm at the output, gain %3 dB").arg(dbm(input), dbm(r.outputDbm), dbm(r.gainDb));
            for (const InterceptResult::Order& o : r.orders) {
                result.log << prefix + QString("OIP%1 = %2 dBm, IIP%1 = %3 dBm   (product of %4 dBm at %5 MHz)")
                                           .arg(QString::number(o.n), dbm(o.oipDbm), dbm(o.iipDbm), dbm(o.productDbm)).arg(o.freqHz / 1e6, 0, 'f', 4);
            }
            if (r.orders.empty()) notes << "no distortion found: the device is linear, or the input power is too low";

            // An intercept point does not depend on the input power, unless the device is close to compression.
            QStringList ignored;
            const InterceptResult lower = measureOddOrders(path, center, spacing, input - 3.0, ignored);
            if (r.order(3) && lower.order(3) && std::abs(r.order(3)->oipDbm - lower.order(3)->oipDbm) > 0.3) {
                notes << "warning: OIP3 changes with the input power, because the device is close to compression; lower the input power";
            }
            for (const QString& line : notes) result.log << prefix + line;
            result.results.push_back(std::move(r));
        } catch (const std::exception& e) {
            result.log << prefix + "ERROR - " + QString::fromUtf8(e.what());
        }
    }
    return result;
}

}  // namespace rf
