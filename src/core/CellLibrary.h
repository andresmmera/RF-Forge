#pragma once
/// \file CellLibrary.h
/// \brief Access from a block to the circuit-level cells of its project.
/// \ingroup core

#include <QString>
#include <QStringList>

namespace rf {

class Circuit;

/// \brief Implemented by Project; used by CellBlock to find the cell it refers to.
class CellLibrary {
public:
    virtual ~CellLibrary() = default;
    /// The schematic of a circuit-level cell, or nullptr.
    virtual const Circuit* circuitCell(const QString& name) const = 0;
    virtual QStringList circuitCellNames() const = 0;
};

}  // namespace rf
