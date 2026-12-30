#pragma once
/// \file CircuitElements.h
/// \brief Elements of circuit-level cells: R, L, C, lines, stubs, S-parameter files, ports, ground...
/// \ingroup blocks
///
/// A circuit-level cell is an electrical network, not a signal flow diagram: its elements have
/// pins without direction. The pins of an element are its input ports followed by its output
/// ports (the left and the right side of the symbol).
///
/// Every element with N pins is described by N linear equations between its pin voltages V
/// (referred to ground) and the currents I that flow INTO its pins:
///
///     A V + B I = 0
///
/// This form has no singular cases (ideal shorts, transformers and lossless lines at any
/// length are all fine), unlike a Y or Z matrix. CircuitSolver assembles the equations.

#include <vector>

#include "core/Block.h"

namespace rf {

/// \brief Square complex matrix, row-major.
struct ComplexMatrix {
    explicit ComplexMatrix(int size) : n(size), data(static_cast<std::size_t>(size) * size) {}
    Complex& operator()(int row, int col) { return data[static_cast<std::size_t>(row) * n + col]; }
    const Complex& operator()(int row, int col) const { return data[static_cast<std::size_t>(row) * n + col]; }
    int n;
    std::vector<Complex> data;
};

/// \brief Base of the blocks that belong in circuit-level cells.
class CircuitElement : public Block {
public:
    using Block::Block;
    CellLevel level() const override { return CellLevel::Circuit; }
    bool acceptsSParameterFile() const override { return false; }
    QString inputName(int index) const override { return QString::number(index + 1); }
    QString outputName(int index) const override { return QString::number(inputCount() + index + 1); }
    int pinCount() const { return inputCount() + outputCount(); }

    /// \brief Fills the element equations A V + B I = 0 at a frequency. The matrices arrive zeroed.
    /// Ports, ground and the elements without pins have none.
    virtual void equations(double /*freqHz*/, ComplexMatrix& /*a*/, ComplexMatrix& /*b*/) const {}
};

/// \brief Resistor.
class ResistorElement : public CircuitElement {
public:
    static inline const QString kTypeName = QStringLiteral("Resistor");
    explicit ResistorElement(int id);
    Kind kind() const override { return Kind::Resistor; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    void equations(double freqHz, ComplexMatrix& a, ComplexMatrix& b) const override;
};

/// \brief Inductor with a quality factor (series loss resistance wL/Q).
class InductorElement : public CircuitElement {
public:
    static inline const QString kTypeName = QStringLiteral("Inductor");
    explicit InductorElement(int id);
    Kind kind() const override { return Kind::Inductor; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    void equations(double freqHz, ComplexMatrix& a, ComplexMatrix& b) const override;
};

/// \brief Capacitor with a quality factor (parallel loss conductance wC/Q).
class CapacitorElement : public CircuitElement {
public:
    static inline const QString kTypeName = QStringLiteral("Capacitor");
    explicit CapacitorElement(int id);
    Kind kind() const override { return Kind::Capacitor; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    void equations(double freqHz, ComplexMatrix& a, ComplexMatrix& b) const override;
};

/// \brief Base of the elements made of transmission line: length (electrical or physical) and loss.
class LineElement : public CircuitElement {
public:
    using CircuitElement::CircuitElement;
    bool isParameterVisible(const QString& key) const override;

protected:
    void addLengthParameters(double degrees);
    QString lengthText() const;
    /// Propagation constant times length, (alpha + j beta) l.
    Complex gammaLength(double freqHz) const;
};

/// \brief Transmission line between two pins (ground is the return conductor).
class TransmissionLineElement : public LineElement {
public:
    static inline const QString kTypeName = QStringLiteral("Transmission Line");
    explicit TransmissionLineElement(int id);
    Kind kind() const override { return Kind::TransmissionLine; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    void equations(double freqHz, ComplexMatrix& a, ComplexMatrix& b) const override;
};

/// \brief Open- or short-circuited stub (one pin).
class StubElement : public LineElement {
public:
    static inline const QString kTypeName = QStringLiteral("Stub");
    explicit StubElement(int id);
    Kind kind() const override { return Kind::Stub; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    int outputCount() const override { return 0; }
    void equations(double freqHz, ComplexMatrix& a, ComplexMatrix& b) const override;
};

/// \brief Two coupled lines given by their even- and odd-mode impedances.
/// Line A joins pins 1 and 3, line B joins pins 2 and 4.
class CoupledLinesElement : public LineElement {
public:
    static inline const QString kTypeName = QStringLiteral("Coupled Lines");
    explicit CoupledLinesElement(int id);
    Kind kind() const override { return Kind::CoupledLines; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    int inputCount() const override { return 2; }
    int outputCount() const override { return 2; }
    void equations(double freqHz, ComplexMatrix& a, ComplexMatrix& b) const override;
};

/// \brief Ideal transformer: primary between pins 1 and 2, secondary between pins 3 and 4.
class TransformerElement : public CircuitElement {
public:
    static inline const QString kTypeName = QStringLiteral("Transformer");
    explicit TransformerElement(int id);
    Kind kind() const override { return Kind::Transformer; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    int inputCount() const override { return 2; }
    int outputCount() const override { return 2; }
    void equations(double freqHz, ComplexMatrix& a, ComplexMatrix& b) const override;
};

/// \brief Voltage-controlled current source, the core of a transistor's small-signal model.
/// The current gm (V1 - V2) flows inside the element from pin 3 to pin 4.
class VccsElement : public CircuitElement {
public:
    static inline const QString kTypeName = QStringLiteral("VCCS");
    explicit VccsElement(int id);
    Kind kind() const override { return Kind::Vccs; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    int inputCount() const override { return 2; }
    int outputCount() const override { return 2; }
    void equations(double freqHz, ComplexMatrix& a, ComplexMatrix& b) const override;
};

/// \brief N-port described by a Touchstone file; the extension (.sNp) sets the number of pins.
class SParameterFileElement : public CircuitElement {
public:
    static inline const QString kTypeName = QStringLiteral("S-Parameter File");
    explicit SParameterFileElement(int id);
    Kind kind() const override { return Kind::SParameterFile; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    int inputCount() const override;
    int outputCount() const override;
    void equations(double freqHz, ComplexMatrix& a, ComplexMatrix& b) const override;

private:
    int filePorts() const;
};

/// \brief Ground (0 V).
class GroundElement : public CircuitElement {
public:
    static inline const QString kTypeName = QStringLiteral("Ground");
    using CircuitElement::CircuitElement;
    Kind kind() const override { return Kind::Ground; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override { return QString(); }
    int outputCount() const override { return 0; }
};

/// \brief Numbered port of the cell, with its reference impedance.
class PortElement : public CircuitElement {
public:
    static inline const QString kTypeName = QStringLiteral("Port");
    static constexpr int kMaxPorts = 9;
    explicit PortElement(int id);
    Kind kind() const override { return Kind::Port; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    int inputCount() const override { return 0; }
    int portNumber() const { return static_cast<int>(number("port")); }
};

/// \brief Sweep settings of a circuit-level cell (no pins).
class SweepElement : public CircuitElement {
public:
    static inline const QString kTypeName = QStringLiteral("S-Parameter Sweep");
    explicit SweepElement(int id);
    Kind kind() const override { return Kind::Analyzer; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    int inputCount() const override { return 0; }
    int outputCount() const override { return 0; }
};

/// \brief Nonlinear and noise data of a circuit-level cell (no pins).
///
/// S-parameters are linear, so this block has no effect on them. It gives the cell its
/// output-referred OIP3, OIP2 and OP1dB when a Circuit Cell block uses it in a system-level cell.
class NonlinearElement : public CircuitElement {
public:
    static inline const QString kTypeName = QStringLiteral("Nonlinear Parameters");
    explicit NonlinearElement(int id);
    Kind kind() const override { return Kind::Nonlinear; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    int inputCount() const override { return 0; }
    int outputCount() const override { return 0; }
    bool isParameterVisible(const QString& key) const override;

    bool isNonlinear() const { return text("model") == "Nonlinear"; }
    bool hasNoiseFigure() const { return text("noise") == "Given"; }
};

}  // namespace rf
