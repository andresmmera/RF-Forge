// Tests of circuit-level cells (no test framework): the solver against closed-form results, the
// project file, and the use of a circuit-level cell in a system-level one.

#include <cstdio>

#include <QFile>
#include <QTemporaryDir>

#include "blocks/CellBlock.h"
#include "blocks/CircuitElements.h"
#include "core/CascadeAnalysis.h"
#include "core/CircuitSolver.h"
#include "core/NetworkAnalysis.h"
#include "core/Project.h"
#include "core/Simulator.h"
#include "dsp/Spectrum.h"

using namespace rf;

static int failures = 0;
static void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}
static void checkNear(Complex actual, Complex expected, double tolerance, const char* what) {
    const bool ok = std::abs(actual - expected) <= tolerance;
    check(ok, what);
    if (!ok) std::printf("     got %g%+gj, expected %g%+gj\n", actual.real(), actual.imag(), expected.real(), expected.imag());
}
template <class F>
static bool throws(F f) {
    try { f(); } catch (const std::exception&) { return true; }
    return false;
}

/// Small helper to write netlists.
struct Net {
    Circuit c;
    Net() { c.setLevel(CellLevel::Circuit); }
    Block* add(const QString& type, std::initializer_list<std::pair<const char*, QVariant>> params = {}) {
        Block* b = c.addBlock(type, {});
        for (const auto& [key, value] : params) check(b->setParameter(key, value), key);
        return b;
    }
    Block* port(int number, double z0 = 50.0) { return add("Port", {{"port", number}, {"z0", z0}}); }
    static Pin pin(const Block* b, int number) {  // numbered from 1: inputs, then outputs
        return number <= b->inputCount() ? Pin{b->id(), false, number - 1} : Pin{b->id(), true, number - 1 - b->inputCount()};
    }
    void wire(const Block* a, int pa, const Block* b, int pb) {
        if (!c.join(pin(a, pa), pin(b, pb))) check(false, "wire accepted");
    }
    std::vector<Complex> solve(double f, double z = 0.0) const { return CircuitSolver(c).solve(f, z); }
};

/// Port 1 - element pins 1..2 - port 2.
static Net series(const QString& type, std::initializer_list<std::pair<const char*, QVariant>> params) {
    Net n;
    Block *p1 = n.port(1), *p2 = n.port(2), *e = n.add(type, params);
    n.wire(p1, 1, e, 1);
    n.wire(e, 2, p2, 1);
    return n;
}

static void testElements() {
    const Complex j(0, 1);
    const double f = 1.7e9, w = 2 * kPi * f;

    auto s = series("Resistor", {{"ohms", 100.0}}).solve(f);
    checkNear(s[0], 0.5, 1e-9, "Series 100 ohm: S11");
    checkNear(s[2], 0.5, 1e-9, "Series 100 ohm: S21");
    checkNear(series("Resistor", {{"ohms", 0.0}}).solve(f)[2], 1.0, 1e-9, "Series 0 ohm is a through");

    Complex z = Complex(1.0 / 40, 1) * w * 5e-9;
    checkNear(series("Inductor", {{"nH", 5.0}, {"q", 40.0}}).solve(f)[2], 100.0 / (100.0 + z), 1e-9, "Series inductor with Q");
    z = 1.0 / (Complex(1.0 / 200, 1) * w * 2e-12);
    checkNear(series("Capacitor", {{"pF", 2.0}, {"q", 200.0}}).solve(f)[2], 100.0 / (100.0 + z), 1e-9, "Series capacitor with Q");
    checkNear(series("Capacitor", {{"pF", 2.0}}).solve(0)[2], 0.0, 1e-6, "A capacitor is open at DC");

    {   // shunt capacitor: two wires on one pin, and a ground
        Net n;
        Block *p1 = n.port(1), *p2 = n.port(2), *c = n.add("Capacitor", {{"pF", 3.0}}), *g = n.add("Ground");
        n.wire(p1, 1, c, 1);
        n.wire(p2, 1, c, 1);
        n.wire(c, 2, g, 1);
        checkNear(n.solve(f)[2], 2.0 / (2.0 + 50.0 * j * w * 3e-12), 1e-9, "Shunt capacitor");
    }

    // Quarter-wave line of 100 ohm: Zin = 200 ohm.
    const auto line = series("Transmission Line", {{"z0", 100.0}, {"degrees", 90.0}, {"refMHz", 1700.0}});
    checkNear(line.solve(f)[0], 150.0 / 250.0, 1e-9, "Quarter-wave transformer: S11");
    checkNear(line.solve(2 * f)[0], 0.0, 1e-9, "Half-wave line is transparent");
    s = series("Transmission Line", {{"lengthMode", "Physical"}, {"lengthMm", 10.0}, {"epsEff", 4.0}, {"lossDb", 1.0}, {"refMHz", 1700.0}}).solve(f);
    checkNear(s[2], std::polar(std::pow(10.0, -1.0 / 20), -w * 2 * 0.01 / 299792458.0), 1e-9, "Physical length and loss");

    for (const bool open : {true, false}) {
        Net n;
        Block *p = n.port(1), *stub = n.add("Stub", {{"end", open ? "Open" : "Short"}, {"z0", 70.0}, {"degrees", 30.0}, {"refMHz", 1700.0}});
        n.wire(p, 1, stub, 1);
        const double t = std::tan(kPi / 6);
        const Complex zin = open ? 70.0 / (j * t) : 70.0 * j * t;
        checkNear(n.solve(f)[0], (zin - 50.0) / (zin + 50.0), 1e-9, open ? "Open stub" : "Short-circuited stub");
    }

    {   // backward-wave coupler: C = (Ze - Zo) / (Ze + Zo), matched because Ze Zo = 50^2
        Net n;
        const double c = 0.5, ze = 50 * std::sqrt((1 + c) / (1 - c)), zo = 2500 / ze;
        Block* k = n.add("Coupled Lines", {{"z0e", ze}, {"z0o", zo}, {"degrees", 90.0}, {"refMHz", 1700.0}});
        for (int i = 1; i <= 4; ++i) n.wire(n.port(i), 1, k, i);
        s = n.solve(f);
        checkNear(s[0], 0.0, 1e-9, "Coupler: matched");
        checkNear(s[4], c, 1e-9, "Coupler: coupled port");
        checkNear(s[8], -j * std::sqrt(1 - c * c), 1e-9, "Coupler: through port");
        checkNear(s[12], 0.0, 1e-9, "Coupler: isolated port");
    }
    {
        Net n;
        Block *p1 = n.port(1, 200.0), *p2 = n.port(2), *t = n.add("Transformer", {{"ratio", 2.0}}), *g = n.add("Ground");
        n.wire(p1, 1, t, 1); n.wire(t, 2, g, 1); n.wire(t, 3, p2, 1); n.wire(t, 4, g, 1);
        s = n.solve(f);
        checkNear(s[0], 0.0, 1e-9, "2:1 transformer matches 200 to 50 ohm");
        checkNear(s[2], 1.0, 1e-9, "Transformer has no loss");
    }
    {   // S21 = -2 gm z0 with open input and output
        Net n;
        Block *p1 = n.port(1), *p2 = n.port(2), *q = n.add("VCCS", {{"gmMs", 40.0}}), *g = n.add("Ground");
        n.wire(p1, 1, q, 1); n.wire(q, 2, g, 1); n.wire(q, 3, p2, 1); n.wire(q, 4, g, 1);
        s = n.solve(f);
        checkNear(s[2], -4.0, 1e-7, "Controlled source: gain and sign");
        checkNear(s[1], 0.0, 1e-9, "Controlled source: no reverse transmission");
    }
    {   // resistive three-port divider
        Net n;
        Block *a = n.add("Resistor", {{"ohms", 50.0 / 3}}), *b = n.add("Resistor", {{"ohms", 50.0 / 3}}), *c = n.add("Resistor", {{"ohms", 50.0 / 3}});
        n.wire(n.port(1), 1, a, 1); n.wire(n.port(2), 1, b, 1); n.wire(n.port(3), 1, c, 1);
        n.wire(a, 2, b, 2); n.wire(b, 2, c, 2);
        s = n.solve(f);
        checkNear(s[0], 0.0, 1e-9, "Resistive divider: matched");
        checkNear(s[3], 0.5, 1e-9, "Resistive divider: -6 dB");
        checkNear(s[7], 0.5, 1e-9, "Resistive divider: outputs are not isolated");
    }
}

static void testFile() {
    QTemporaryDir dir;
    const QString path = dir.filePath("part.s2p");
    QFile file(path);
    check(file.open(QIODevice::WriteOnly), "temporary file");
    file.write("# GHz S RI R 75\n1 0.1 0.2 0.7 -0.3 0.05 0.01 -0.2 0.1\n3 0.1 0.2 0.7 -0.3 0.05 0.01 -0.2 0.1\n");
    file.close();
    Net n;
    Block *p1 = n.port(1, 75.0), *p2 = n.port(2, 75.0), *e = n.add("S-Parameter File", {{"sparamFile", path}});
    n.wire(p1, 1, e, 1);
    n.wire(e, 2, p2, 1);
    const auto s = n.solve(2e9);
    checkNear(s[0], {0.1, 0.2}, 1e-9, "S-parameter file: S11");
    checkNear(s[1], {0.05, 0.01}, 1e-9, "S-parameter file: S12");
    checkNear(s[2], {0.7, -0.3}, 1e-9, "S-parameter file: S21");
    check(std::abs(n.solve(2e9, 50.0)[0] - s[0]) > 0.01, "The file's reference impedance is converted");
    e->setParameter("sparamFile", "part.s5p");
    check(e->inputCount() == 2 && e->outputCount() == 3, "The extension sets the number of pins");
    check(throws([&] { n.solve(2e9); }), "A missing file is an error");
}

static void testErrors() {
    Net n;
    check(throws([&] { CircuitSolver s(n.c); }), "A cell without ports is an error");
    Block* p1 = n.port(1);
    checkNear(n.solve(1e9)[0], 1.0, 1e-9, "An unconnected port is an open circuit");
    Block* other = n.port(1);
    check(throws([&] { CircuitSolver s(n.c); }), "Repeated port numbers are an error");
    other->setParameter("port", 3);
    check(throws([&] { CircuitSolver s(n.c); }), "A gap in the port numbers is an error");
    n.c.removeBlock(other->id());
    Block *l = n.add("Inductor"), *c = n.add("Capacitor");  // a loop that touches nothing else
    n.wire(l, 1, c, 1);
    n.wire(l, 2, c, 2);
    checkNear(n.solve(1e9)[0], 1.0, 1e-6, "A floating part does not disturb the rest");
    check(!n.c.join(Net::pin(l, 1), Net::pin(c, 1)) && !n.c.join(Net::pin(l, 1), Net::pin(l, 2)), "Repeated wires are refused");
    check(!n.c.addBlock("Amplifier", {}), "System blocks do not go in a circuit-level cell");
    check(n.c.block(p1->id()) == p1, "Port is kept");
}

/// Project with a circuit-level pi attenuator of 6 dB and a system-level cell that uses it.
static void testInSystem() {
    Project project;
    Project::Cell& sys = project.addCell("System");
    Project::Cell& pad = project.addCircuitCell("Pad");
    auto find = [&](Block::Kind kind, int nth) {
        for (const auto& b : pad.circuit.blocks()) if (b->kind() == kind && nth-- == 0) return b.get();
        return static_cast<Block*>(nullptr);
    };
    check(find(Block::Kind::Nonlinear, 0) && find(Block::Kind::Analyzer, 0) && find(Block::Kind::Port, 1), "A new circuit cell has ports, sweep and nonlinear data");
    const double k = std::pow(10.0, 6.0 / 20);
    Block *a = pad.circuit.addBlock("Resistor", {}), *b = pad.circuit.addBlock("Resistor", {}), *c = pad.circuit.addBlock("Resistor", {});
    Block* g = pad.circuit.addBlock("Ground", {});
    a->setParameter("ohms", 50 * (k + 1) / (k - 1));
    c->setParameter("ohms", 50 * (k + 1) / (k - 1));
    b->setParameter("ohms", 25 * (k * k - 1) / k);
    auto join = [&](Block* x, int px, Block* y, int py) { check(pad.circuit.join(Net::pin(x, px), Net::pin(y, py)), "joined"); };
    join(find(Block::Kind::Port, 0), 1, a, 1); join(a, 1, b, 1); join(b, 2, c, 1); join(c, 1, find(Block::Kind::Port, 1), 1);
    join(a, 2, g, 1); join(c, 2, g, 1);
    a->setRotation(90);

    Block* src = sys.circuit.addBlock("Source", {});
    src->setParameter("mode", "Two-tone");
    src->setParameter("powerDbm", 0.0);
    Block* cell = sys.circuit.addBlock("Circuit Cell", {});
    Block* scope = sys.circuit.addBlock("Scope", {});
    Block* vna = sys.circuit.addBlock("Network Analyzer", {});
    check(cell->text("cell") == "Pad", "The block starts with the first circuit-level cell");
    sys.circuit.connect(src->id(), cell->id());
    sys.circuit.connect(cell->id(), scope->id());

    auto outputPower = [&](const Circuit& circuit) {
        const SimulationResult r = runSimulation(circuit, true);
        for (const QString& line : r.log) if (line.contains("ERROR")) std::printf("     %s\n", qPrintable(line));
        return r.connectionSignals.count(2) ? r.connectionSignals.at(2).averagePowerDbm() - r.connectionSignals.at(1).averagePowerDbm() : NAN;
    };
    checkNear(outputPower(sys.circuit), -6.0, 0.02, "The circuit's S21 applies in the time domain");
    const StageSpec linear = cell->stageSpec(2e9);
    checkNear(linear.noiseFigureDb, 6.0, 1e-6, "Noise figure of a passive cell is its loss");
    check(std::isinf(linear.oip3Dbm), "Linear by default");

    Block* n = find(Block::Kind::Nonlinear, 0);
    n->setParameter("model", "Nonlinear");
    n->setParameter("oip3Dbm", 10.0);
    n->setParameter("op1dBDbm", 0.0);
    n->setParameter("oip2Dbm", 40.0);
    check(cell->stageSpec(2e9).oip3Dbm == 10.0 && cell->stageSpec(2e9).op1dBDbm == 0.0, "Cascade budget uses the cell's OIP3 and OP1dB");
    src->setParameter("tonePowerDbm", -13.0);  // two tones of -13 dBm: -19 dBm out, IM3 at 3*(-19) - 2*10 = -77 dBm
    const SimulationResult run = runSimulation(sys.circuit, true);
    const Spectrum spectrum = computeSpectrum(run.connectionSignals.at(2), 16384);
    const double f0 = src->number("centerMHz") * 1e6, spacing = src->number("toneSpacingMHz") * 1e6;
    auto tone = [&](double f) { return bandPowerDbm(spectrum, f - 4 * spectrum.binWidthHz, f + 4 * spectrum.binWidthHz); };
    checkNear(tone(f0 + spacing / 2), -19.0, 0.1, "Two-tone output level");
    checkNear(tone(f0 + 1.5 * spacing), -77.0, 0.3, "IM3 level follows from the cell's OIP3");

    // File round trip: the system cell comes first and refers to a cell that is read later.
    project.addCell("Other");
    sys.circuit.connect(vna->id(), 0, cell->id(), 0);
    Project loaded;
    QString error;
    check(loaded.fromJson(project.toJson(), &error), "Project with both levels loads");
    check(loaded.toJson() == project.toJson(), "Project round trip is exact");
    check(loaded.cell(1).circuit.level() == CellLevel::Circuit, "The level is kept");
    Project moved = std::move(loaded);
    checkNear(outputPower(moved.cell(0).circuit), -6.0, 0.1, "References survive moving the project");

    check(moved.renameCell(1, "Attenuator") && moved.cell(0).circuit.block(cell->id())->text("cell") == "Attenuator", "Renaming a cell updates its users");
    check(moved.usersOfCell(1).size() == 1, "Users of a cell are listed");
    moved.removeCell(1);
    check(throws([&] { moved.cell(0).circuit.block(cell->id())->stageSpec(1e9); }), "A missing cell is reported");
    check(!runSimulation(moved.cell(0).circuit, true).log.filter("ERROR").isEmpty(), "... and does not stop the program");

    const NetworkAnalysisResult net = runNetworkAnalysis(pad.circuit);
    check(net.sweeps.size() == 1 && net.sweeps[0].freqHz.size() == 601, "The sweep block runs in the circuit-level cell");
    checkNear(net.sweeps[0].s(2, 1)[300], 1 / k, 1e-9, "Swept S21");
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);  // keep the output if a test crashes (MSVC rejects _IOLBF without a size)
    testElements();
    testFile();
    testErrors();
    testInSystem();
    std::printf(failures ? "\n%d FAILED\n" : "\nAll circuit tests passed\n", failures);
    return failures ? 1 : 0;
}
