#pragma once
/// \file SchematicScene.h
/// \brief Editable schematic of one cell, drawn on an engineering drawing sheet.
/// \ingroup gui
///
/// The scene edits a Circuit owned by the project and keeps its graphics items
/// in sync with it:
///   * add blocks (addBlock), move them by dragging (they snap to the grid);
///   * wire them by dragging from a green output port to a blue input port;
///   * select + delete blocks and wires;
///   * place graphs, text blocks (markdown) and images around the schematic.
/// All structural edits go through the Circuit, so the model is always the
/// source of truth.
///
/// ### The sheet
/// The background is a drawing sheet (A4..A1, landscape) with an engineering
/// grid (20 px = 5 mm), a frame with zone references (columns 1, 2, 3... and
/// rows A, B, C...) and a title block at the bottom right (title, company,
/// author, date, revision, cell name, sheet number, comment) like in KiCad.
/// Double-click the title block to edit it.

#include <map>

#include <QGraphicsScene>

#include "core/Project.h"
#include "gui/GraphItem.h"
#include "gui/NoteItem.h"

namespace rf {

class BlockItem;
class PortItem;
class WireItem;

/// \brief Editable schematic sheet of one cell (see the file description).
class SchematicScene : public QGraphicsScene {
    Q_OBJECT
public:
    /// \param cell    The cell to edit; must outlive the scene.
    /// \param parent  Qt parent object.
    explicit SchematicScene(Project::Cell& cell, QObject* parent = nullptr);

    const Circuit& circuit() const { return circuit_; }
    Project::Cell& cell() { return cell_; }

    /// \brief Sheet rectangle in scene coordinates (origin at the top-left corner).
    QRectF sheetRect() const;
    /// \brief Area inside the frame, where the schematic is drawn.
    QRectF frameRect() const;
    /// \brief Title block rectangle (bottom right inside the frame).
    QRectF titleBlockRect() const;
    /// \brief Paper size in scene pixels (4 px per mm) for "A4".."A1".
    static QSizeF sheetSize(const QString& name);

    /// \brief Sets the "sheet i of n" shown in the title block (1-based).
    void setSheetNumber(int index, int total);
    /// \brief Call after the sheet size / title block fields changed.
    void sheetChanged();

    /// \brief Rebuilds all graphics items from the circuit (call once after
    /// creating the scene for an already populated circuit).
    void rebuild();
    /// \brief Adds a block at `position` (snapped to the grid by the item).
    Block* addBlock(const QString& typeName, const QPointF& position);
    /// \brief Connects output 0 of one block to the first free input of another.
    bool connectBlocks(int fromBlock, int toBlock);
    /// \brief Joins two ports, in any order. Returns false if the topology rules forbid it.
    bool joinPins(const Pin& a, const Pin& b);
    void deleteSelection();
    void selectAll();
    /// \brief The selected blocks with the wires between them, graphs, text blocks and images, as JSON. Empty: nothing selected.
    QByteArray copySelection() const;
    /// \brief Adds what copySelection() returned, centred at a position, and selects it. False if nothing fits this cell.
    bool paste(const QByteArray& copied, const QPointF& position);
    /// \brief Replaces the contents of the cell except its name and display settings (undo). Keeps the selection.
    void restore(const QJsonObject& cell);
    /// \brief Turns the selected component symbols by 90 degrees.
    void rotateSelection();
    /// \brief Selects one block and scrolls to it.
    void selectBlock(int blockId);

    // ---- Graphs ------------------------------------------------------------
    /// \brief Sets the function that draws the plots of the graphs.
    void setGraphPainter(const GraphItem::Painter& painter) { graphPainter_ = painter; }
    /// \brief Adds a graph of a display, below the schematic if there is room, else around `fallback`.
    void addGraph(const QString& display, const QPointF& fallback);
    void setGraphDisplay(int graphId, const QString& display);
    /// \brief Changes the name above a graph; an empty one restores that of its display.
    void setGraphName(int graphId, const QString& name);
    void removeGraph(int graphId);
    /// \brief Redraws the graphs of a display.
    void updateGraphs(const QString& display);

    // ---- Text blocks and images ----------------------------------------------
    /// \brief Adds a text block centred at `position`, moved inside the frame if it sticks out.
    void addText(const QString& markdown, const QPointF& position);
    /// \brief Adds an image (PNG or JPEG file) likewise, reduced if it is large. False if it cannot be read.
    bool addImage(const QByteArray& file, const QPointF& position);
    /// \brief Replaces the markdown of a text block.
    void setText(int noteId, const QString& markdown);
    void removeNote(int noteId);

    /// \brief Redraws all blocks and re-creates ports after parameter changes
    /// (e.g. a splitter's number of outputs).
    void refreshBlocks();

signals:
    /// Emitted for any structural or parameter-level edit made in the scene.
    void circuitEdited();
    /// The single selected block, or nullptr if none / several are selected.
    void blockSelected(rf::Block* block);
    /// Graphs were added, removed or show another display. The circuit is the same.
    void graphsEdited();
    /// The user double-clicked the plot of a graph.
    void graphActivated(const QString& display);
    /// The user double-clicked the name of a graph.
    void graphRenameRequested(int graphId);
    /// The user asked for the context menu of a graph.
    void graphMenuRequested(int graphId, const QPoint& screenPos);
    /// The user double-clicked a text block.
    void textActivated(int noteId);
    /// The user asked for the context menu of a text block or image.
    void noteMenuRequested(int noteId, const QPoint& screenPos);
    /// The user asked for the context menu of the empty sheet.
    void sheetMenuRequested(const QPointF& position, const QPoint& screenPos);
    /// The user double-clicked a block.
    void blockActivated(rf::Block* block);
    /// The user double-clicked the title block.
    void titleBlockActivated();

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;
    void contextMenuEvent(QGraphicsSceneContextMenuEvent* event) override;
    void drawBackground(QPainter* painter, const QRectF& rect) override;

private:
    PortItem* portAt(const QPointF& scenePos) const;
    PortItem* wireEndAt(const QPointF& scenePos) const;  ///< A pin of the wire at this point.
    void addBlockItem(Block* block);
    void addGraphItem(int graphId);
    void addNoteItem(int noteId);
    void placeNote(Project::Note note, const QPointF& centre);
    void addWireItem(const Connection& connection);
    void removeWireItem(int connectionId, bool removeFromCircuit);
    void removeBlockItem(int blockId);
    void clearItems();
    void onSelectionChanged();
    void drawSheet(QPainter* painter, const QRectF& exposed);
    void drawTitleBlock(QPainter* painter);

    Project::Cell& cell_;
    Circuit& circuit_;
    std::map<int, BlockItem*> blockItems_;  ///< by block id
    std::map<int, WireItem*> wireItems_;    ///< by connection id
    std::map<int, GraphItem*> graphItems_;  ///< by graph id
    std::map<int, NoteItem*> noteItems_;    ///< by note id
    GraphItem::Painter graphPainter_;
    WireItem* pendingWire_ = nullptr;       ///< wire being dragged, if any
    int sheetIndex_ = 1, sheetTotal_ = 1;
};

}  // namespace rf
