#pragma once
/// \file Project.h
/// A project is a named list of cells; each cell holds one schematic
/// (Circuit). Cells are independent: typical use is one cell for the
/// transmitter chain and another for an S-parameter test bench of the same
/// device. A cell is either system level (signal flow) or circuit level (components); a
/// circuit-level cell can be used in system-level ones through a CellBlock, by name.
/// Cells are heap-allocated, so references to a cell's rf::Circuit stay
/// valid while other cells are added or removed.
///
/// File format (".rfproj", JSON):
///   { "version": 2, "name": ..., "settings": {...},
///     "cells": [ { "name": ..., "circuit": {circuit JSON}, "displays": {...}, "graphs": [...],
///                  "notes": [ {"text": markdown | "image": base64 file, "x", "y", "width", "height"}, ... ] }, ... ] }
/// Legacy single-circuit files (".rfsim", version 1) load as a one-cell project.

#include <map>
#include <memory>
#include <vector>

#include <QByteArray>
#include <QJsonObject>
#include <QRectF>
#include <QString>

#include "core/CellLibrary.h"
#include "core/Circuit.h"
#include "core/SheetInfo.h"

namespace rf {

/// \brief A named list of cells.
class Project {
public:
    /// \brief A graph placed on the sheet. It shows the plot of an instrument display of the cell.
    struct Graph {
        QString display;  ///< "Spectrum 1", "Network 2", ...
        QRectF rect;      ///< Place on the sheet, in scene pixels.
        QString name;     ///< Name written above the plot; empty: that of the display.
        const QString& title() const { return name.isEmpty() ? display : name; }
        QJsonObject toJson() const;
        static Graph fromJson(const QJsonObject& json);
    };

    /// \brief A text block or an image placed on the sheet.
    struct Note {
        QString markdown;  ///< The text, if there is no image.
        QByteArray image;  ///< Image file (PNG or JPEG), stored inside the project.
        QRectF rect;       ///< Place on the sheet, in scene pixels.
        bool isImage() const { return !image.isEmpty(); }
        QJsonObject toJson() const;
        static Note fromJson(const QJsonObject& json);
    };

    /// \brief One cell: name, sheet information and schematic.
    struct Cell {
        QString name;
        SheetInfo sheet;  ///< Paper size and title block fields.
        Circuit circuit;
        /// Settings of the instrument windows for this cell, by display name ("Spectrum 1": {...}).
        /// Written and read by the GUI; the engine does not use them.
        QJsonObject displays;
        QJsonObject sweep;        ///< Set-up of the parameter sweep, written and read by the GUI.
        std::map<int, Graph> graphs;  ///< Graphs on the sheet, by an arbitrary id.

        std::map<int, Note> notes;    ///< Text blocks and images on the sheet, by an arbitrary id.

        QJsonObject toJson() const;
        /// Replaces the sheet, display settings, graphs and notes, but not the name and the circuit.
        void readDrawing(const QJsonObject& json);

        /// Adds a graph and returns its id.
        int addGraph(const Graph& graph);
        /// Adds a text block or image and returns its id.
        int addNote(const Note& note);
    };

    Project();

    /// Project name (the file name when saved).
    const QString& name() const { return name_; }
    /// Sets the project name.
    void setName(const QString& name) { name_ = name; }

    /// Number of cells (always at least one after loading).
    int cellCount() const { return static_cast<int>(library_->cells.size()); }
    /// The cell at an index (0-based).
    Cell& cell(int index) const { return *library_->cells.at(static_cast<std::size_t>(index)); }

    /// Adds an empty cell. An empty or taken name is replaced by "Cell N".
    Cell& addCell(const QString& name = QString(), CellLevel level = CellLevel::System);
    /// Adds a circuit-level cell that holds two ports, a sweep and the nonlinear parameters.
    Cell& addCircuitCell(const QString& name = QString());
    /// Appends a copy of a cell named "<name> copy".
    Cell& duplicateCell(int index);
    void removeCell(int index);
    /// Renames a cell and the references to it. False if the name is empty or taken.
    bool renameCell(int index, const QString& name);
    /// Names of the blocks that use a circuit-level cell, as "cell / block".
    QStringList usersOfCell(int index) const;
    bool isNameTaken(const QString& name, int ignoreIndex = -1) const;

    /// Free-form view settings (FFT size, ...) stored with the project.
    QJsonObject settings;

    QJsonObject toJson() const;
    /// Replaces the content. Accepts project (v2) and legacy circuit (v1) files.
    bool fromJson(const QJsonObject& root, QString* error);

private:
    QString uniqueName(const QString& base) const;

    /// The cells. On the heap, so that blocks can keep a pointer to it when the project is moved.
    struct Library : CellLibrary {
        std::vector<std::unique_ptr<Cell>> cells;
        const Circuit* circuitCell(const QString& name) const override;
        QStringList circuitCellNames() const override;
    };

    QString name_ = "Untitled";
    std::unique_ptr<Library> library_;
};

}  // namespace rf
