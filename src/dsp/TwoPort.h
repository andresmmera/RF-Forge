#pragma once
/// \file TwoPort.h
/// Two-port scattering parameters (50 ohm reference) and their cascade.
///
/// Convention: port 1 = block input, port 2 = block output.
///   b1 = S11 a1 + S12 a2
///   b2 = S21 a1 + S22 a2

#include <cmath>
#include <complex>

namespace rf {

/// Complex number type used for S-parameters.
using Complex = std::complex<double>;

/// \brief 2x2 S-parameter matrix at one frequency.
struct TwoPort {
    Complex s11{0.0, 0.0};
    Complex s12{0.0, 0.0};
    Complex s21{0.0, 0.0};
    Complex s22{0.0, 0.0};

    /// Ideal matched through connection.
    static TwoPort thru() {
        TwoPort t;
        t.s21 = t.s12 = 1.0;
        return t;
    }
};

/// S-parameters of `a` followed by `b` (port 2 of a joined to port 1 of b).
/// Includes the multiple reflections between the two (the 1/(1 - S22a S11b)
/// term), so mismatches interact correctly.
inline TwoPort cascade(const TwoPort& a, const TwoPort& b) {
    Complex d = 1.0 - a.s22 * b.s11;
    if (std::abs(d) < 1e-12) d = 1e-12;  // resonance guard
    TwoPort r;
    r.s11 = a.s11 + a.s12 * a.s21 * b.s11 / d;
    r.s21 = a.s21 * b.s21 / d;
    r.s12 = a.s12 * b.s12 / d;
    r.s22 = b.s22 + b.s12 * b.s21 * a.s22 / d;
    return r;
}

}  // namespace rf
