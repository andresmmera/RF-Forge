#pragma once
/// \file Project.h
/// A project is a named list of cells; each cell holds one schematic
/// (Circuit). Cells are independent: typical use is one cell for the
/// transmitter chain and another for an S-parameter test bench of the same
/// device. Cells are heap-allocated, so references to a cell's rf::Circuit stay
/// valid while other cells are added or removed.
///
/// File format (".rfproj", JSON):
///   { "version": 2, "name": ..., "settings": {...},
///     "cells": [ { "name": ..., "circuit": {circuit JSON}, "displays": {...} }, ... ] }
/// Legacy single-circuit files (".rfsim", version 1) load as a one-cell project.

#include <memory>
#include <vector>

#include <QJsonObject>
#include <QString>

#include "core/Circuit.h"
#include "core/SheetInfo.h"

namespace rf {

/// \brief A named list of cells.
class Project {
public:
    /// \brief One cell: name, sheet information and schematic.
    struct Cell {
        QString name;
        SheetInfo sheet;  ///< Paper size and title block fields.
        Circuit circuit;
        /// Settings of the instrument windows for this cell, by display name ("Spectrum 1": {...}).
        /// Written and read by the GUI; the engine does not use them.
        QJsonObject displays;
    };

    /// Project name (the file name when saved).
    const QString& name() const { return name_; }
    /// Sets the project name.
    void setName(const QString& name) { name_ = name; }

    /// Number of cells (always at least one after loading).
    int cellCount() const { return static_cast<int>(cells_.size()); }
    /// The cell at an index (0-based).
    Cell& cell(int index) const { return *cells_.at(static_cast<std::size_t>(index)); }

    /// Adds an empty cell. An empty or taken name is replaced by "Cell N".
    Cell& addCell(const QString& name = QString());
    /// Appends a copy of a cell named "<name> copy".
    Cell& duplicateCell(int index);
    void removeCell(int index);
    bool renameCell(int index, const QString& name);  ///< False if the name is empty or taken.
    bool isNameTaken(const QString& name, int ignoreIndex = -1) const;

    /// Free-form view settings (FFT size, ...) stored with the project.
    QJsonObject settings;

    QJsonObject toJson() const;
    /// Replaces the content. Accepts project (v2) and legacy circuit (v1) files.
    bool fromJson(const QJsonObject& root, QString* error);

private:
    QString uniqueName(const QString& base) const;

    QString name_ = "Untitled";
    std::vector<std::unique_ptr<Cell>> cells_;
};

}  // namespace rf
