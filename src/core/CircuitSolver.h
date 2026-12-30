#pragma once
/// \file CircuitSolver.h
/// \brief S-parameters of a circuit-level cell.
/// \ingroup core
///
/// Modified nodal analysis at one frequency. The unknowns are the voltage of every net, the
/// current into every element pin and the current entering at every port. The equations are
/// the elements' own (see CircuitElement), Kirchhoff's current law at every net, and at every
/// port  V + z I = 2 sqrt(z) a.  One solution per incident wave a gives a column of S from
/// b = (V - z I) / (2 sqrt(z)).

#include <vector>

#include "core/Circuit.h"

namespace rf {

class CircuitElement;
class NonlinearElement;
class PortElement;

/// \brief Solver bound to one circuit. The circuit must outlive it and keep its topology.
class CircuitSolver {
public:
    /// \throws std::runtime_error if the port numbers are not 1, 2, ... N.
    explicit CircuitSolver(const Circuit& circuit);

    int portCount() const { return static_cast<int>(ports_.size()); }

    /// \brief S-parameters at a frequency, row-major: S(row, col) = result[row * N + col].
    /// \param referenceOhms Reference impedance of every port; 0 uses the impedance of each port.
    /// \throws std::runtime_error if an element fails or the circuit has no unique solution.
    std::vector<Complex> solve(double freqHz, double referenceOhms = 0.0) const;

private:
    struct Element {
        const CircuitElement* block;
        std::vector<int> nets;  ///< Net of each pin; -1 is ground.
    };
    std::vector<Element> elements_;
    std::vector<const PortElement*> ports_;  ///< Ordered by port number.
    std::vector<int> portNets_;
    int netCount_ = 0;
    int pinCount_ = 0;
};

/// \brief The cell's Nonlinear Parameters block (the first one), or nullptr.
const NonlinearElement* nonlinearElement(const Circuit& circuit);

}  // namespace rf
