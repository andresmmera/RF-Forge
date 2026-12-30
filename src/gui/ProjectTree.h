#pragma once
/// \file ProjectTree.h
/// \brief Tree with the cells of the project and the blocks inside them; all cell management starts here.
/// \ingroup gui
///
///     Project
///       System level
///         Transmitter        <- click: open the cell
///           Power amplifier  <- click: open the cell and select the block
///       Circuit level
///         Input filter
///
/// The widget only shows the project and reports what the user asks for; MainWindow acts.

#include <QWidget>

#include "core/Project.h"

class QTreeWidget;
class QTreeWidgetItem;

namespace rf {

/// \brief Project tree (see the file description).
class ProjectTree : public QWidget {
    Q_OBJECT
public:
    explicit ProjectTree(QWidget* parent = nullptr);

    /// \brief Shows a project. Expanded cells stay expanded.
    void setProject(const Project& project, int currentCell);
    /// \brief Marks the open cell.
    void setCurrentCell(int cell);

signals:
    void cellRequested(int cell);
    void blockRequested(int cell, int blockId);
    void newCellRequested(rf::CellLevel level);
    void renameRequested(int cell);
    void duplicateRequested(int cell);
    void deleteRequested(int cell);
    void sheetRequested(int cell);
    /// Place a circuit-level cell in the open system-level cell.
    void placeRequested(int cell);

private:
    void showMenu(const QPoint& position);
    void request(QTreeWidgetItem* item);

    QTreeWidget* tree_;
    int currentCell_ = -1;
    bool currentIsSystem_ = true;
};

}  // namespace rf
