#include "dsp/FilterPrototype.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "core/Units.h"

namespace rf {
namespace {

/// Complete elliptic integral of the first kind K(k) by the arithmetic-geometric mean.
double ellipticK(double k) {
    double a = 1.0, b = std::sqrt(1.0 - k * k);
    for (int i = 0; i < 40 && std::abs(a - b) > 1e-16; ++i) {
        const double next = 0.5 * (a + b);
        b = std::sqrt(a * b);
        a = next;
    }
    return kPi / (2.0 * a);
}

/// Nome q = exp(-pi K'/K).
double nome(double k) { return std::exp(-kPi * ellipticK(std::sqrt(1.0 - k * k)) / ellipticK(k)); }

/// Jacobi elliptic functions sn, cn, dn for parameter m = k^2 (0 < m < 1), by the
/// descending AGM / Landen method (Abramowitz & Stegun 16.4).
void jacobi(double u, double m, double& sn, double& cn, double& dn) {
    std::vector<double> a{1.0}, c{std::sqrt(m)};
    double b = std::sqrt(1.0 - m);
    int n = 0;
    while (std::abs(c.back()) > 1e-16 && n < 30) {
        const double an = 0.5 * (a.back() + b), cn_ = 0.5 * (a.back() - b);
        b = std::sqrt(a.back() * b);
        a.push_back(an);
        c.push_back(cn_);
        ++n;
    }
    double phi = std::ldexp(a.back() * u, n);
    for (int i = n; i > 0; --i) phi = 0.5 * (phi + std::asin(c[static_cast<std::size_t>(i)] / a[static_cast<std::size_t>(i)] * std::sin(phi)));
    sn = std::sin(phi);
    cn = std::cos(phi);
    dn = std::sqrt(1.0 - m * sn * sn);
}

/// Chebyshev polynomial T_n(x), safe against overflow.
double chebyshev(int n, double x) {
    x = std::abs(x);
    if (x <= 1.0) return std::cos(n * std::acos(x));
    const double arg = n * std::acosh(x);
    return arg > 340.0 ? 1e147 : std::cosh(arg);
}

}  // namespace

FilterPrototype::FilterPrototype(FilterApproximation approximation, int order, double rippleDb, double stopbandDb)
    : approximation_(approximation), order_(std::max(1, order)) {
    rippleDb = std::max(rippleDb, 1e-3);
    stopbandDb = std::max(stopbandDb, rippleDb + 0.5);
    switch (approximation_) {
        case FilterApproximation::Butterworth:
            break;
        case FilterApproximation::Chebyshev1:
            epsilon_ = std::sqrt(std::pow(10.0, rippleDb / 10.0) - 1.0);
            break;
        case FilterApproximation::Chebyshev2:
            epsilon_ = 1.0 / std::sqrt(std::pow(10.0, stopbandDb / 10.0) - 1.0);
            stopbandEdge_ = 1.0;
            break;
        case FilterApproximation::Elliptic: {
            epsilon_ = std::sqrt(std::pow(10.0, rippleDb / 10.0) - 1.0);
            // Discrimination factor and the degree equation q(k) = q(k1)^(1/n).
            const double k1 = epsilon_ / std::sqrt(std::pow(10.0, stopbandDb / 10.0) - 1.0);
            const double q = std::pow(nome(k1), 1.0 / order_);
            double theta2 = 0.0, theta3 = 1.0;
            for (int m = 0; m < 12; ++m) theta2 += std::pow(q, m * (m + 1));
            theta2 *= 2.0 * std::pow(q, 0.25);
            for (int m = 1; m < 12; ++m) theta3 += 2.0 * std::pow(q, m * m);
            const double k = (theta2 / theta3) * (theta2 / theta3);  // selectivity: x_s = 1/k
            stopbandEdge_ = 1.0 / k;
            const double K = ellipticK(k);
            for (int i = 1; i <= order_ / 2; ++i) {
                double sn, cn, dn;
                jacobi((2.0 * i - 1.0) / order_ * K, k * k, sn, cn, dn);
                const double z = cn / dn;  // zero of R: cd((2i-1)K/n, k)
                zerosSq_.push_back(z * z);
                polesSq_.push_back(stopbandEdge_ * stopbandEdge_ / (z * z));
            }
            double r = (order_ % 2) ? 1.0 : 1.0;  // normalise R(1) = 1
            for (std::size_t i = 0; i < zerosSq_.size(); ++i) r *= (1.0 - zerosSq_[i]) / (1.0 - polesSq_[i]);
            r0_ = 1.0 / std::abs(r);
            break;
        }
    }
}

double FilterPrototype::powerGain(double x) const {
    x = std::abs(x);
    switch (approximation_) {
        case FilterApproximation::Butterworth:
            return 1.0 / (1.0 + std::pow(x, 2.0 * order_));
        case FilterApproximation::Chebyshev1: {
            const double t = chebyshev(order_, x);
            return 1.0 / (1.0 + epsilon_ * epsilon_ * t * t);
        }
        case FilterApproximation::Chebyshev2: {
            if (x < 1e-9) return 1.0;
            const double t = chebyshev(order_, 1.0 / x);
            const double a = epsilon_ * epsilon_ * t * t;
            return a / (1.0 + a);
        }
        case FilterApproximation::Elliptic: {
            double r = (order_ % 2) ? x : 1.0;
            const double x2 = x * x;
            for (std::size_t i = 0; i < zerosSq_.size(); ++i) {
                double den = x2 - polesSq_[i];
                if (std::abs(den) < 1e-12) den = 1e-12;  // exactly on a pole: a transmission zero
                r *= (x2 - zerosSq_[i]) / den;
            }
            r *= r0_;
            return 1.0 / (1.0 + epsilon_ * epsilon_ * r * r);
        }
    }
    return 1.0;
}

}  // namespace rf
