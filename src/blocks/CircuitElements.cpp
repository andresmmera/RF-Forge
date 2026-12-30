#include "blocks/CircuitElements.h"

#include <algorithm>
#include <stdexcept>

#include <QFileInfo>
#include <QRegularExpression>

namespace rf {
namespace {

constexpr double kSpeedOfLight = 299792458.0;
const char* const kElectrical = "Electrical";
const char* const kPhysical = "Physical";

/// Two pins joined by a series impedance: V1 - V2 = Z I1, I1 + I2 = 0.
void seriesImpedance(Complex z, ComplexMatrix& a, ComplexMatrix& b) {
    a(0, 0) = 1.0;
    a(0, 1) = -1.0;
    b(0, 0) = -z;
    b(1, 0) = b(1, 1) = 1.0;
}

double omega(double freqHz) { return 2.0 * kPi * freqHz; }
QString shortNumber(double v) { return QString::number(v, 'g', 5); }
QString withQ(const QString& value, double q) { return q > 0.0 ? value + QString("\nQ %1").arg(shortNumber(q)) : value; }

Parameter impedance(const QString& key, const QString& label, double value) {
    return Parameter::number(key, label, "Ω", value, 0.1, 10000.0, 3);
}
Parameter qualityFactor() { return Parameter::number("q", "Quality factor (0 = lossless)", "", 0.0, 0.0, 1e6, 1); }

}  // namespace

// ---- R, L, C ----------------------------------------------------------------------

ResistorElement::ResistorElement(int id) : CircuitElement(id) {
    addParameter(Parameter::number("ohms", "Resistance", "Ω", 50.0, 0.0, 1e9, 4));
}
QString ResistorElement::summary() const { return shortNumber(number("ohms")) + " Ω"; }
void ResistorElement::equations(double, ComplexMatrix& a, ComplexMatrix& b) const { seriesImpedance(number("ohms"), a, b); }

InductorElement::InductorElement(int id) : CircuitElement(id) {
    addParameter(Parameter::number("nH", "Inductance", "nH", 5.0, 0.0, 1e9, 5));
    addParameter(qualityFactor());
}
QString InductorElement::summary() const { return withQ(shortNumber(number("nH")) + " nH", number("q")); }
void InductorElement::equations(double f, ComplexMatrix& a, ComplexMatrix& b) const {
    const double x = omega(f) * number("nH") * 1e-9, q = number("q");
    seriesImpedance(Complex(q > 0.0 ? x / q : 0.0, x), a, b);
}

CapacitorElement::CapacitorElement(int id) : CircuitElement(id) {
    addParameter(Parameter::number("pF", "Capacitance", "pF", 1.0, 0.0, 1e9, 5));
    addParameter(qualityFactor());
}
QString CapacitorElement::summary() const { return withQ(shortNumber(number("pF")) + " pF", number("q")); }
void CapacitorElement::equations(double f, ComplexMatrix& a, ComplexMatrix& b) const {
    const double s = omega(f) * number("pF") * 1e-12, q = number("q");
    const Complex y(q > 0.0 ? s / q : 0.0, s);
    a(0, 0) = y;  // Y (V1 - V2) = I1: valid down to DC, where a capacitor is an open circuit
    a(0, 1) = -y;
    b(0, 0) = -1.0;
    b(1, 0) = b(1, 1) = 1.0;
}

// ---- Lines --------------------------------------------------------------------------

void LineElement::addLengthParameters(double degrees) {
    addParameter(Parameter::choice("lengthMode", "Length given as", {kElectrical, kPhysical}, kElectrical));
    addParameter(Parameter::number("degrees", "Electrical length (at reference)", "°", degrees, 0.0, 100000.0, 3));
    addParameter(Parameter::number("lengthMm", "Physical length", "mm", 20.0, 0.0, 1e7, 4));
    addParameter(Parameter::number("epsEff", "Effective permittivity", "", 1.0, 1.0, 1000.0, 4));
    addParameter(Parameter::number("lossDb", "Loss (at reference, ∝ √f)", "dB", 0.0, 0.0, 1000.0, 4));
    addParameter(Parameter::number("refMHz", "Reference frequency", "MHz", 2000.0, 0.001, 1000000.0, 3));
}

bool LineElement::isParameterVisible(const QString& key) const {
    const bool physical = text("lengthMode") == kPhysical;
    if (key == "degrees") return !physical;
    if (key == "lengthMm" || key == "epsEff") return physical;
    return true;
}

QString LineElement::lengthText() const {
    if (text("lengthMode") == kPhysical) return shortNumber(number("lengthMm")) + " mm";
    return QString("%1° @ %2 MHz").arg(shortNumber(number("degrees")), shortNumber(number("refMHz")));
}

Complex LineElement::gammaLength(double f) const {
    const double ratio = f / (number("refMHz") * 1e6);
    const double alpha = number("lossDb") * std::sqrt(ratio) * std::log(10.0) / 20.0;  // dB -> neper
    const double beta = text("lengthMode") == kPhysical
                            ? omega(f) * std::sqrt(number("epsEff")) / kSpeedOfLight * number("lengthMm") * 1e-3
                            : number("degrees") * kPi / 180.0 * ratio;
    return {alpha, beta};
}

TransmissionLineElement::TransmissionLineElement(int id) : LineElement(id) {
    addParameter(impedance("z0", "Characteristic impedance", 50.0));
    addLengthParameters(90.0);
}
QString TransmissionLineElement::summary() const { return shortNumber(number("z0")) + " Ω\n" + lengthText(); }
void TransmissionLineElement::equations(double f, ComplexMatrix& a, ComplexMatrix& b) const {
    // V1 = cosh V2 - z0 sinh I2,  z0 I1 = sinh V2 - z0 cosh I2
    const Complex g = gammaLength(f), c = std::cosh(g), s = std::sinh(g);
    const double z = number("z0");
    a(0, 0) = 1.0;
    a(0, 1) = -c;
    b(0, 1) = z * s;
    a(1, 1) = -s;
    b(1, 0) = z;
    b(1, 1) = z * c;
}

StubElement::StubElement(int id) : LineElement(id) {
    addParameter(Parameter::choice("end", "Far end", {"Open", "Short"}, "Open"));
    addParameter(impedance("z0", "Characteristic impedance", 50.0));
    addLengthParameters(45.0);
}
QString StubElement::summary() const { return QString("%1 %2 Ω\n%3").arg(text("end"), shortNumber(number("z0")), lengthText()); }
void StubElement::equations(double f, ComplexMatrix& a, ComplexMatrix& b) const {
    const Complex g = gammaLength(f), c = std::cosh(g), s = std::sinh(g);
    const bool open = text("end") == "Open";
    a(0, 0) = open ? s : c;  // open: sinh V = z0 cosh I;  short: cosh V = z0 sinh I
    b(0, 0) = -number("z0") * (open ? c : s);
}

CoupledLinesElement::CoupledLinesElement(int id) : LineElement(id) {
    addParameter(impedance("z0e", "Even-mode impedance", 69.0));
    addParameter(impedance("z0o", "Odd-mode impedance", 36.0));
    addLengthParameters(90.0);
}
QString CoupledLinesElement::summary() const {
    return QString("Ze %1, Zo %2 Ω\n%3").arg(shortNumber(number("z0e")), shortNumber(number("z0o")), lengthText());
}
void CoupledLinesElement::equations(double f, ComplexMatrix& a, ComplexMatrix& b) const {
    // The sum (even) and the difference (odd) of the two lines behave as independent lines.
    // Pins: 0 = A left, 1 = B left, 2 = A right, 3 = B right.
    const Complex g = gammaLength(f), c = std::cosh(g), s = std::sinh(g);
    for (int mode = 0; mode < 2; ++mode) {
        const double z = number(mode == 0 ? "z0e" : "z0o");
        const int row = 2 * mode;
        for (int line = 0; line < 2; ++line) {
            const double sign = (mode == 1 && line == 1) ? -1.0 : 1.0;
            a(row, line) = sign;
            a(row, 2 + line) = -sign * c;
            b(row, 2 + line) = sign * z * s;
            a(row + 1, 2 + line) = -sign * s;
            b(row + 1, line) = sign * z;
            b(row + 1, 2 + line) = sign * z * c;
        }
    }
}

// ---- Transformer, controlled source ----------------------------------------------------

TransformerElement::TransformerElement(int id) : CircuitElement(id) {
    addParameter(Parameter::number("ratio", "Turns ratio primary : secondary", ": 1", 1.0, 0.001, 1000.0, 4));
}
QString TransformerElement::summary() const { return shortNumber(number("ratio")) + " : 1"; }
void TransformerElement::equations(double, ComplexMatrix& a, ComplexMatrix& b) const {
    const double n = number("ratio");
    a(0, 0) = 1.0;  // V1 - V2 = n (V3 - V4)
    a(0, 1) = -1.0;
    a(0, 2) = -n;
    a(0, 3) = n;
    b(1, 0) = b(1, 1) = 1.0;
    b(2, 2) = b(2, 3) = 1.0;
    b(3, 0) = n;  // no power is stored or lost: n I1 + I3 = 0
    b(3, 2) = 1.0;
}

VccsElement::VccsElement(int id) : CircuitElement(id) {
    addParameter(Parameter::number("gmMs", "Transconductance", "mS", 50.0, -1e6, 1e6, 3));
    addParameter(Parameter::number("delayPs", "Delay", "ps", 0.0, 0.0, 1e6, 3));
}
QString VccsElement::summary() const { return shortNumber(number("gmMs")) + " mS"; }
void VccsElement::equations(double f, ComplexMatrix& a, ComplexMatrix& b) const {
    const Complex gm = std::polar(1.0, -omega(f) * number("delayPs") * 1e-12) * (number("gmMs") * 1e-3);
    b(0, 0) = 1.0;  // the control pins draw no current
    b(1, 1) = 1.0;
    a(2, 0) = gm;
    a(2, 1) = -gm;
    b(2, 2) = -1.0;
    b(3, 2) = b(3, 3) = 1.0;
}

// ---- S-parameter file ------------------------------------------------------------------

SParameterFileElement::SParameterFileElement(int id) : CircuitElement(id) {
    addParameter(Parameter::filePath("sparamFile", "Touchstone file (.sNp)", QString(),
                                     "Touchstone (*.s1p *.s2p *.s3p *.s4p *.s5p *.s6p *.s7p *.s8p);;All files (*)"));
}
int SParameterFileElement::filePorts() const {
    static const QRegularExpression extension(R"(\.s(\d+)p$)", QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch m = extension.match(text("sparamFile"));
    return m.hasMatch() ? std::clamp(m.captured(1).toInt(), 1, 32) : 2;
}
int SParameterFileElement::inputCount() const { return filePorts() < 4 ? 1 : filePorts() / 2; }
int SParameterFileElement::outputCount() const { return filePorts() - inputCount(); }
QString SParameterFileElement::summary() const {
    return text("sparamFile").isEmpty() ? QString("(no file)") : QFileInfo(text("sparamFile")).fileName();
}
void SParameterFileElement::equations(double f, ComplexMatrix& a, ComplexMatrix& b) const {
    if (text("sparamFile").isEmpty()) throw std::runtime_error("no S-parameter file selected");
    const Touchstone& t = touchstone();
    const int n = pinCount();
    if (t.ports() != n) throw std::runtime_error("the file does not have the number of ports of its extension");
    for (int r = 0; r < n; ++r) {  // b = S a  <=>  (1 - S) V - z0 (1 + S) I = 0
        for (int c = 0; c < n; ++c) {
            const Complex s = t.at(f, r, c);
            const double one = r == c ? 1.0 : 0.0;
            a(r, c) = one - s;
            b(r, c) = -t.referenceOhms() * (one + s);
        }
    }
}

// ---- Port, sweep, nonlinear data ---------------------------------------------------------

PortElement::PortElement(int id) : CircuitElement(id) {
    addParameter(Parameter::number("port", "Port number", "", 1, 1, kMaxPorts, 0));
    addParameter(impedance("z0", "Reference impedance", 50.0));
}
QString PortElement::summary() const { return shortNumber(number("z0")) + " Ω"; }

SweepElement::SweepElement(int id) : CircuitElement(id) {
    addParameter(Parameter::choice("display", "Display (window)", {"Network 1", "Network 2", "Network 3", "Network 4"}, "Network 1"));
    addParameter(Parameter::number("startMHz", "Start frequency", "MHz", 100.0, 0.001, 1000000.0, 3));
    addParameter(Parameter::number("stopMHz", "Stop frequency", "MHz", 6000.0, 0.001, 1000000.0, 3));
    addParameter(Parameter::number("points", "Sweep points", "", 601, 2, 20001, 0));
}
QString SweepElement::summary() const {
    return QString("%1 - %2 MHz\n%3 points").arg(shortNumber(number("startMHz")), shortNumber(number("stopMHz")))
        .arg(static_cast<int>(number("points")));
}

NonlinearElement::NonlinearElement(int id) : CircuitElement(id) {
    addParameter(Parameter::choice("model", "Behaviour", {"Linear", "Nonlinear"}, "Linear"));
    addParameter(Parameter::number("oip3Dbm", "OIP3", "dBm", 31.0, -50.0, 150.0));
    addParameter(Parameter::number("oip2Dbm", "OIP2", "dBm", 55.0, -50.0, 200.0));
    addParameter(Parameter::number("op1dBDbm", "OP1dB", "dBm", 20.0, -50.0, 150.0));
    addParameter(Parameter::choice("noise", "Noise figure", {"From the losses (passive)", "Given"}, "From the losses (passive)"));
    addParameter(Parameter::number("noiseFigureDb", "Noise figure value", "dB", 3.0, 0.0, 60.0));
}
bool NonlinearElement::isParameterVisible(const QString& key) const {
    if (key == "oip3Dbm" || key == "oip2Dbm" || key == "op1dBDbm") return isNonlinear();
    if (key == "noiseFigureDb") return hasNoiseFigure();
    return true;
}
QString NonlinearElement::summary() const {
    const QString noise = hasNoiseFigure() ? QString(", NF %1 dB").arg(shortNumber(number("noiseFigureDb"))) : QString();
    if (!isNonlinear()) return "Linear" + noise;
    return QString("OIP3 %1, OIP2 %2 dBm\nOP1dB %3 dBm%4")
        .arg(shortNumber(number("oip3Dbm")), shortNumber(number("oip2Dbm")), shortNumber(number("op1dBDbm")), noise);
}

}  // namespace rf
