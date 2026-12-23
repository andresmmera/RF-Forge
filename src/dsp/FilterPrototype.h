#pragma once
/// \file FilterPrototype.h
/// \brief Low-pass filter magnitude responses: Butterworth, Chebyshev I/II, elliptic.
/// \ingroup dsp
///
/// A prototype gives |H|^2 as a function of the normalised frequency x = f / f_edge.
/// Band-pass, band-stop and high-pass filters are obtained by the usual
/// frequency mappings in FilterBlock (x = |f-f0|/(BW/2), x = (BW/2)/|f-f0|, x = f0/f).
///
/// | Approximation | Passband | Stopband | Edge (x = 1) |
/// |---------------|----------|----------|--------------|
/// | Butterworth   | maximally flat | monotonic | -3 dB point |
/// | Chebyshev I   | equiripple (Rp dB) | monotonic, steeper | edge of the ripple band |
/// | Chebyshev II  | monotonic | equiripple at least As dB | start of the stopband |
/// | Elliptic      | equiripple (Rp dB) | equiripple at least As dB | edge of the ripple band |
///
/// The elliptic response uses the Jacobi elliptic rational function; the stopband
/// edge follows from the order, Rp and As (degree equation), see stopbandEdge().

#include <vector>

namespace rf {

/// \brief The four response families of FilterBlock.
enum class FilterApproximation { Butterworth, Chebyshev1, Chebyshev2, Elliptic };

/// \brief Normalised low-pass magnitude response of one filter family and order.
class FilterPrototype {
public:
    /// \param approximation  Response family.
    /// \param order          Filter order n >= 1.
    /// \param rippleDb       Passband ripple Rp (Chebyshev I, elliptic).
    /// \param stopbandDb     Minimum stopband attenuation As (Chebyshev II, elliptic); > rippleDb.
    FilterPrototype(FilterApproximation approximation, int order, double rippleDb, double stopbandDb);

    /// \brief |H(x)|^2, linear power gain at normalised frequency x >= 0.
    double powerGain(double x) const;

    /// \brief Normalised frequency where the stopband starts (elliptic: from the degree
    /// equation; Chebyshev II: 1; others: not defined, returns 0).
    double stopbandEdge() const { return stopbandEdge_; }

private:
    FilterApproximation approximation_;
    int order_;
    double epsilon_ = 0.0;           ///< Ripple factor.
    double stopbandEdge_ = 0.0;
    // Elliptic rational function R(x) = r0 * x^(n mod 2) * prod (x^2 - z_i^2) / (x^2 - p_i^2)
    std::vector<double> zerosSq_, polesSq_;
    double r0_ = 1.0;
};

}  // namespace rf
