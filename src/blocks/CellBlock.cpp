#include "blocks/CellBlock.h"

#include <algorithm>
#include <functional>
#include <stdexcept>

#include "blocks/CircuitElements.h"
#include "core/CellLibrary.h"
#include "core/CircuitSolver.h"
#include "dsp/AmplifierModel.h"
#include "dsp/FrequencyResponse.h"

namespace rf {
namespace {

/// A frequency response evaluated on a grid that is refined where the response bends, then
/// interpolated: solving the circuit for each of the ~10^6 FFT bins would be too slow.
class SampledResponse {
public:
    SampledResponse(double start, double stop, const std::function<Complex(double)>& exact) : exact_(exact) {
        constexpr int kIntervals = 256;
        points_.push_back({start, exact(start)});
        for (int i = 1; i <= kIntervals; ++i) {
            const double f = start + (stop - start) * i / kIntervals;
            refine(points_.back(), {f, exact(f)}, 0);
        }
    }
    Complex operator()(double f) const {
        const auto hi = std::lower_bound(points_.begin(), points_.end(), f, [](const Point& p, double x) { return p.f < x; });
        if (hi == points_.begin()) return points_.front().value;
        if (hi == points_.end()) return points_.back().value;
        const Point& a = *(hi - 1);
        const double w = (f - a.f) / (hi->f - a.f);
        return (1.0 - w) * a.value + w * hi->value;
    }

private:
    struct Point {
        double f;
        Complex value;
    };
    /// Adds the points of the interval (a, b], halving it until its middle is well interpolated.
    void refine(Point a, Point b, int depth) {
        const double f = 0.5 * (a.f + b.f);
        const Point middle{f, exact_(f)};
        const double error = std::abs(middle.value - 0.5 * (a.value + b.value));
        if (depth < 10 && error > 1e-4 * std::max(1e-2, std::abs(middle.value))) {
            refine(a, middle, depth + 1);
            refine(middle, b, depth + 1);
        } else {
            points_.push_back(middle);
            points_.push_back(b);
        }
    }
    const std::function<Complex(double)>& exact_;
    std::vector<Point> points_;
};

double referenceFrequency(const Signal& s) { return s.isReal ? s.sampleRateHz / 4.0 : s.centerFreqHz; }

}  // namespace

CellBlock::CellBlock(int id) : Block(id) { addParameter(Parameter::choice("cell", "Circuit-level cell", {}, QString())); }

void CellBlock::setCellLibrary(const CellLibrary* library) {
    library_ = library;
    updateChoices();
    const QStringList names = library_ ? library_->circuitCellNames() : QStringList();
    if (cellName().isEmpty() && !names.isEmpty()) setParameter("cell", names.first());
}

void CellBlock::updateChoices() {
    QStringList names = library_ ? library_->circuitCellNames() : QStringList();
    if (!names.contains(cellName())) names.prepend(cellName());  // keep showing a reference that is empty or broken
    setChoices("cell", names);
}

const Circuit& CellBlock::circuit() const {
    if (cellName().isEmpty()) throw std::runtime_error("no circuit-level cell selected");
    const Circuit* c = library_ ? library_->circuitCell(cellName()) : nullptr;
    if (!c) throw std::runtime_error("there is no circuit-level cell named \"" + cellName().toStdString() + "\"");
    return *c;
}

int CellBlock::outputCount() const {
    const Circuit* c = library_ ? library_->circuitCell(cellName()) : nullptr;
    if (!c) return 1;
    const auto ports = std::count_if(c->blocks().begin(), c->blocks().end(), [](const auto& b) { return b->kind() == Kind::Port; });
    return std::max(1, static_cast<int>(ports) - 1);
}

QString CellBlock::summary() const {
    const Circuit* c = library_ ? library_->circuitCell(cellName()) : nullptr;
    if (!c) return cellName().isEmpty() ? QString("(no cell selected)") : cellName() + "\n(not found)";
    const NonlinearElement* n = nonlinearElement(*c);
    return cellName() + "\n" + (n ? n->summary().section('\n', 0, 0) : QString("Linear"));
}

TwoPort CellBlock::modelTwoPortBetween(double freqHz, int, int outputPort) const {
    const CircuitSolver solver(circuit());
    const int n = solver.portCount(), out = outputPort + 1;
    if (out >= n) throw std::runtime_error("the cell \"" + cellName().toStdString() + "\" needs at least two ports");
    const std::vector<Complex> s = solver.solve(std::max(freqHz, 1.0), 50.0);
    TwoPort t;
    t.s11 = s[0];
    t.s12 = s[static_cast<std::size_t>(out)];
    t.s21 = s[static_cast<std::size_t>(out) * n];
    t.s22 = s[static_cast<std::size_t>(out) * n + out];
    return t;
}

/// Given in the cell, or that of a passive two-port at 290 K: the inverse of its available gain.
double CellBlock::noiseFigureDb(double centerFreqHz) const {
    const NonlinearElement* n = nonlinearElement(circuit());
    if (n && n->hasNoiseFigure()) return n->number("noiseFigureDb");
    const TwoPort t = twoPort(centerFreqHz);
    const double available = std::norm(t.s21) / std::max(1.0 - std::norm(t.s22), 1e-12);
    return std::max(0.0, -10.0 * std::log10(std::max(available, 1e-20)));
}

bool CellBlock::isPassive() const {
    const NonlinearElement* n = nonlinearElement(circuit());
    return !(n && n->hasNoiseFigure());
}

StageSpec CellBlock::stageSpec(double centerFreqHz) const {
    StageSpec s = Block::stageSpec(centerFreqHz);
    if (const NonlinearElement* n = nonlinearElement(circuit()); n && n->isNonlinear()) {
        s.oip3Dbm = n->number("oip3Dbm");
        s.op1dBDbm = n->number("op1dBDbm");
    }
    return s;
}

std::vector<Signal> CellBlock::processPorts(const std::vector<const Signal*>& inputs, QStringList& log) const {
    const Signal& in = *inputs.front();
    const NonlinearElement* nonlinear = nonlinearElement(circuit());
    const double reference = std::max(referenceFrequency(in), 1.0);
    // Absolute frequencies covered by the signal (applyComplexResponse asks for |f| only).
    const double low = in.centerFreqHz - in.sampleRateHz / 2.0, high = in.centerFreqHz + in.sampleRateHz / 2.0;
    const double start = low <= 0.0 && high >= 0.0 ? 0.0 : std::min(std::abs(low), std::abs(high));
    const double stop = std::max(std::abs(low), std::abs(high));

    std::vector<Signal> outputs;
    for (int port = 0; port < outputCount(); ++port) {
        const std::function<Complex(double)> s21 = [&](double f) { return twoPortBetween(f, 0, port).s21; };
        const SampledResponse response(start, stop, s21);
        const double gain = std::abs(s21(reference));
        if (gain > 1.0 && in.noiseEnabled && !(nonlinear && nonlinear->hasNoiseFigure())) {
            log << "note: the cell has gain but no noise figure; set it in its Nonlinear Parameters block";
        }
        if (nonlinear && nonlinear->isNonlinear()) {
            const double g = std::max(gain, 1e-9);
            const AmplifierModel model({20.0 * std::log10(g), nonlinear->number("op1dBDbm"), nonlinear->number("oip3Dbm"), nonlinear->number("oip2Dbm")});
            if (const QString warning = model.consistencyWarning(); !warning.isEmpty()) log << warning;
            outputs.push_back(amplifySignal(applyComplexResponse(in, [&](double f) { return response(f) / g; }), model, log));
        } else {
            outputs.push_back(applyComplexResponse(in, response));
        }
        // With one output Block::run() already added the noise at the input.
        if (outputCount() > 1) addPassiveNoise(outputs.back(), in, std::min(1.0, gain * gain), 31u + static_cast<unsigned>(port));
    }
    return outputs;
}

}  // namespace rf
