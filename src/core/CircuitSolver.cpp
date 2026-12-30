#include "core/CircuitSolver.h"

#include <algorithm>
#include <map>
#include <numeric>
#include <stdexcept>

#include "blocks/CircuitElements.h"

namespace rf {
namespace {

/// Leakage from every net to ground (1 Tohm). It defines the voltage of nets that would float.
constexpr double kLeakageSiemens = 1e-12;

/// Solves m x = rhs in place (Gaussian elimination, partial pivoting); `rhs` has `columns` columns.
void solveLinear(ComplexMatrix& m, std::vector<Complex>& rhs, int columns) {
    const int n = m.n;
    for (int r = 0; r < n; ++r) {  // same scale for every equation, so that pivots can be compared
        double largest = 0.0;
        for (int c = 0; c < n; ++c) largest = std::max(largest, std::abs(m(r, c)));
        if (!(largest > 0.0)) throw std::runtime_error("the circuit has no unique solution");
        for (int c = 0; c < n; ++c) m(r, c) /= largest;
        for (int c = 0; c < columns; ++c) rhs[static_cast<std::size_t>(r) * columns + c] /= largest;
    }
    for (int k = 0; k < n; ++k) {
        int pivot = k;
        for (int r = k + 1; r < n; ++r) {
            if (std::norm(m(r, k)) > std::norm(m(pivot, k))) pivot = r;
        }
        if (!(std::abs(m(pivot, k)) > 1e-18)) {
            throw std::runtime_error("the circuit has no unique solution (check for loops of ideal short circuits)");
        }
        if (pivot != k) {
            for (int c = k; c < n; ++c) std::swap(m(k, c), m(pivot, c));
            for (int c = 0; c < columns; ++c) std::swap(rhs[static_cast<std::size_t>(k) * columns + c], rhs[static_cast<std::size_t>(pivot) * columns + c]);
        }
        for (int r = k + 1; r < n; ++r) {
            if (m(r, k) == Complex{}) continue;
            const Complex factor = m(r, k) / m(k, k);
            for (int c = k + 1; c < n; ++c) m(r, c) -= factor * m(k, c);
            for (int c = 0; c < columns; ++c) rhs[static_cast<std::size_t>(r) * columns + c] -= factor * rhs[static_cast<std::size_t>(k) * columns + c];
        }
    }
    for (int k = n - 1; k >= 0; --k) {
        for (int c = 0; c < columns; ++c) {
            Complex x = rhs[static_cast<std::size_t>(k) * columns + c];
            for (int j = k + 1; j < n; ++j) x -= m(k, j) * rhs[static_cast<std::size_t>(j) * columns + c];
            rhs[static_cast<std::size_t>(k) * columns + c] = x / m(k, k);
        }
    }
}

}  // namespace

CircuitSolver::CircuitSolver(const Circuit& circuit) {
    // Number all pins, then join those connected by wires (union-find).
    std::map<int, int> firstPin;  // block id -> its first pin
    int pins = 0;
    for (const auto& block : circuit.blocks()) {
        firstPin[block->id()] = pins;
        pins += block->inputCount() + block->outputCount();
    }
    std::vector<int> parent(static_cast<std::size_t>(pins));
    std::iota(parent.begin(), parent.end(), 0);
    auto root = [&](int p) {
        while (parent[p] != p) p = parent[p] = parent[parent[p]];
        return p;
    };
    auto pinIndex = [&](const Pin& pin) {
        return firstPin.at(pin.block) + (pin.isOutput ? circuit.block(pin.block)->inputCount() : 0) + pin.index;
    };
    for (const Connection& c : circuit.connections()) parent[root(pinIndex(c.start()))] = root(pinIndex(c.end()));

    std::map<int, int> netOfRoot;
    for (const auto& block : circuit.blocks()) {
        if (block->kind() == Block::Kind::Ground) netOfRoot[root(firstPin[block->id()])] = -1;
    }
    auto netOf = [&](int pin) {
        const auto [it, isNew] = netOfRoot.try_emplace(root(pin), netCount_);
        if (isNew) ++netCount_;
        return it->second;
    };

    std::map<int, std::pair<const PortElement*, int>> byNumber;
    for (const auto& block : circuit.blocks()) {
        const auto* element = dynamic_cast<const CircuitElement*>(block.get());
        if (!element || element->pinCount() == 0 || element->kind() == Block::Kind::Ground) continue;
        const int first = firstPin[block->id()];
        if (const auto* port = dynamic_cast<const PortElement*>(element)) {
            if (!byNumber.try_emplace(port->portNumber(), port, netOf(first)).second) {
                throw std::runtime_error("two ports have the number " + std::to_string(port->portNumber()));
            }
            continue;
        }
        Element e{element, {}};
        for (int i = 0; i < element->pinCount(); ++i) e.nets.push_back(netOf(first + i));
        pinCount_ += element->pinCount();
        elements_.push_back(std::move(e));
    }
    if (byNumber.empty()) throw std::runtime_error("the cell has no Port");
    if (byNumber.rbegin()->first != static_cast<int>(byNumber.size())) {
        throw std::runtime_error("the ports must be numbered 1, 2, ... without gaps");
    }
    for (const auto& [number, port] : byNumber) {
        ports_.push_back(port.first);
        portNets_.push_back(port.second);
    }
}

std::vector<Complex> CircuitSolver::solve(double freqHz, double referenceOhms) const {
    const int ports = portCount();
    const int firstPortCurrent = netCount_ + pinCount_;
    const int size = firstPortCurrent + ports;
    ComplexMatrix m(size);
    std::vector<Complex> x(static_cast<std::size_t>(size) * ports);

    // Rows 0..nets-1: the currents leaving each net add up to zero.
    for (int net = 0; net < netCount_; ++net) m(net, net) = kLeakageSiemens;
    int current = netCount_;  // column of the current element's first pin current, and its first row
    for (const Element& e : elements_) {
        const int n = static_cast<int>(e.nets.size());
        ComplexMatrix a(n), b(n);
        try {
            e.block->equations(freqHz, a, b);
        } catch (const std::exception& error) {
            throw std::runtime_error(e.block->name().toStdString() + ": " + error.what());
        }
        for (int pin = 0; pin < n; ++pin) {
            const int net = e.nets[static_cast<std::size_t>(pin)];
            if (net >= 0) m(net, current + pin) += 1.0;
            for (int row = 0; row < n; ++row) {
                if (net >= 0) m(current + row, net) += a(row, pin);
                m(current + row, current + pin) += b(row, pin);
            }
        }
        current += n;
    }
    auto reference = [&](int port) {
        return referenceOhms > 0.0 ? referenceOhms : ports_[static_cast<std::size_t>(port)]->number("z0");
    };
    for (int port = 0; port < ports; ++port) {
        const int net = portNets_[static_cast<std::size_t>(port)], row = firstPortCurrent + port;
        if (net >= 0) {
            m(net, row) -= 1.0;  // the port current enters the net
            m(row, net) += 1.0;
        }
        m(row, row) += reference(port);
        x[static_cast<std::size_t>(row) * ports + port] = 2.0 * std::sqrt(reference(port));
    }

    solveLinear(m, x, ports);

    std::vector<Complex> s(static_cast<std::size_t>(ports) * ports);
    for (int r = 0; r < ports; ++r) {
        const int net = portNets_[static_cast<std::size_t>(r)];
        for (int c = 0; c < ports; ++c) {
            const Complex v = net >= 0 ? x[static_cast<std::size_t>(net) * ports + c] : Complex{};
            const Complex i = x[static_cast<std::size_t>(firstPortCurrent + r) * ports + c];
            s[static_cast<std::size_t>(r) * ports + c] = (v - reference(r) * i) / (2.0 * std::sqrt(reference(r)));
        }
    }
    return s;
}

const NonlinearElement* nonlinearElement(const Circuit& circuit) {
    for (const auto& block : circuit.blocks()) {
        if (const auto* n = dynamic_cast<const NonlinearElement*>(block.get())) return n;
    }
    return nullptr;
}

}  // namespace rf
