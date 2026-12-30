#pragma once
/// \file CellBlock.h
/// \brief System-level block that uses a circuit-level cell of the same project.
///
/// Port 1 of the cell is the input; ports 2, 3, ... are the outputs. In the network analyzer the
/// block shows the S-parameters of the circuit (50 ohm). In the time-domain run each output is
/// the input filtered by S(k,1) (magnitude and phase), followed by the nonlinearity given in the
/// cell's Nonlinear Parameters block.

#include "core/Block.h"

namespace rf {

class Circuit;

/// \brief Uses a circuit-level cell in a system schematic (see the file description).
class CellBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("Circuit Cell");

    explicit CellBlock(int id);

    Kind kind() const override { return Kind::Cell; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    int outputCount() const override;
    bool acceptsSParameterFile() const override { return false; }
    void setCellLibrary(const CellLibrary* library) override;
    void updateChoices() override;

    std::vector<Signal> processPorts(const std::vector<const Signal*>& inputs, QStringList& log) const override;
    double noiseFigureDb(double centerFreqHz) const override;
    /// Its noise comes from its losses only (no noise figure is given in the cell).
    bool isPassive() const override;
    StageSpec stageSpec(double centerFreqHz) const override;

    QString cellName() const { return text("cell"); }

protected:
    TwoPort modelTwoPortBetween(double freqHz, int inputPort, int outputPort) const override;

private:
    const Circuit& circuit() const;  ///< Throws if the cell does not exist.

    const CellLibrary* library_ = nullptr;
};

}  // namespace rf
