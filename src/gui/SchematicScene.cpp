#include "gui/SchematicScene.h"

#include <algorithm>
#include <cmath>
#include <set>

#include <QGraphicsSceneContextMenuEvent>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineF>
#include <QPainter>

#include "gui/BlockItem.h"
#include "gui/Style.h"
#include "gui/WireItem.h"

namespace rf {
namespace {
constexpr qreal kFrameMargin = 40.0;   // sheet edge -> frame
constexpr qreal kZoneSize = 200.0;     // target width of a reference zone
constexpr qreal kTitleW = 560.0, kTitleH = 144.0;
}  // namespace

SchematicScene::SchematicScene(Project::Cell& cell, QObject* parent)
    : QGraphicsScene(parent), cell_(cell), circuit_(cell.circuit) {
    sheetChanged();
    connect(this, &QGraphicsScene::selectionChanged, this, &SchematicScene::onSelectionChanged);
}

// ---- Sheet geometry ---------------------------------------------------------------

QSizeF SchematicScene::sheetSize(const QString& name) {
    // 4 px per mm; landscape. The 20 px grid is therefore 5 mm.
    if (name == "A4") return {1188, 840};
    if (name == "A2") return {2376, 1680};
    if (name == "A1") return {3360, 2376};
    return {1680, 1188};  // A3
}

QRectF SchematicScene::sheetRect() const { return QRectF(QPointF(0, 0), sheetSize(cell_.sheet.size)); }

QRectF SchematicScene::frameRect() const {
    return sheetRect().adjusted(kFrameMargin, kFrameMargin, -kFrameMargin, -kFrameMargin);
}

QRectF SchematicScene::titleBlockRect() const {
    const QRectF f = frameRect();
    return QRectF(f.right() - kTitleW, f.bottom() - kTitleH, kTitleW, kTitleH);
}

void SchematicScene::setSheetNumber(int index, int total) {
    sheetIndex_ = index;
    sheetTotal_ = total;
    update();
}

void SchematicScene::sheetChanged() {
    setSceneRect(sheetRect().adjusted(-160, -160, 160, 160));
    update();
}

// ---- Model <-> items ------------------------------------------------------------

Block* SchematicScene::addBlock(const QString& typeName, const QPointF& position) {
    // Blocks are added in the middle of the view: do not hide one behind another.
    QPointF free = position;
    auto taken = [&] {
        return std::any_of(circuit_.blocks().begin(), circuit_.blocks().end(),
                           [&](const auto& b) { return QLineF(b->position(), free).length() < BlockItem::kGrid; });
    };
    while (taken()) free += QPointF(2 * BlockItem::kGrid, 2 * BlockItem::kGrid);
    Block* block = circuit_.addBlock(typeName, free);
    if (block) {
        addBlockItem(block);
        emit circuitEdited();
    }
    return block;
}

bool SchematicScene::connectBlocks(int fromBlock, int toBlock) {
    const Connection* c = circuit_.connect(fromBlock, toBlock);
    if (!c) return false;
    addWireItem(*c);
    emit circuitEdited();
    return true;
}

bool SchematicScene::joinPins(const Pin& a, const Pin& b) {
    const Connection* c = circuit_.join(a, b);
    if (!c) return false;
    addWireItem(*c);
    emit circuitEdited();
    return true;
}

void SchematicScene::rotateSelection() {
    for (QGraphicsItem* item : selectedItems()) {
        if (auto* b = qgraphicsitem_cast<BlockItem*>(item)) b->rotateBlock();
    }
}

// ---- Graphs -----------------------------------------------------------------------

void SchematicScene::addGraphItem(int id) {
    auto* item = new GraphItem(id, cell_.graphs.at(id), graphPainter_);
    addItem(item);
    graphItems_[id] = item;
}

void SchematicScene::addGraph(const QString& display, const QPointF& fallback) {
    const QSizeF size(520, 320);
    const QRectF content = itemsBoundingRect();
    const QRectF area = frameRect().adjusted(10, 10, -10, -10);
    QRectF rect(fallback - QPointF(size.width() / 2, size.height() / 2), size);
    if (!content.isEmpty()) {
        for (const QPointF& corner : {content.bottomLeft() + QPointF(20, 30), content.topRight() + QPointF(30, 20)}) {
            const QRectF candidate(corner, size);
            if (area.contains(candidate) && !titleBlockRect().intersects(candidate)) { rect = candidate; break; }
        }
    }
    addGraphItem(cell_.addGraph({display, rect}));
    GraphItem* item = graphItems_.rbegin()->second;
    item->setPos(rect.topLeft());  // snaps to the grid
    cell_.graphs.rbegin()->second.rect.moveTopLeft(item->pos());
    clearSelection();
    item->setSelected(true);
    for (QGraphicsView* view : views()) view->ensureVisible(item);
    emit graphsEdited();
}

void SchematicScene::setGraphDisplay(int id, const QString& display) {
    graphItems_.at(id)->setDisplay(display);
    emit graphsEdited();
}

void SchematicScene::setGraphName(int id, const QString& name) { graphItems_.at(id)->setName(name); }

void SchematicScene::removeGraph(int id) {
    delete graphItems_.at(id);
    graphItems_.erase(id);
    cell_.graphs.erase(id);
    emit graphsEdited();
}

void SchematicScene::updateGraphs(const QString& display) {
    for (const auto& [id, item] : graphItems_) {
        if (item->display() == display) item->update();
    }
}

// ---- Text blocks and images ---------------------------------------------------------

void SchematicScene::addNoteItem(int id) {
    auto* item = new NoteItem(id, cell_.notes.at(id));
    addItem(item);
    noteItems_[id] = item;
}

void SchematicScene::placeNote(Project::Note note, const QPointF& centre) {
    const int id = cell_.addNote(note);
    addNoteItem(id);
    NoteItem* item = noteItems_.at(id);
    const QSizeF size = cell_.notes.at(id).rect.size();  // the item knows the height of a text
    const QRectF area = frameRect();
    QPointF corner = centre - QPointF(size.width() / 2, size.height() / 2);
    corner.setX(std::max(area.left(), std::min(corner.x(), area.right() - size.width())));
    corner.setY(std::max(area.top(), std::min(corner.y(), area.bottom() - size.height())));
    item->setPos(corner);  // snaps to the grid
    auto covered = [&] {   // the same place as another one, e.g. pasted twice
        return std::any_of(noteItems_.begin(), noteItems_.end(), [&](const auto& n) { return n.second != item && n.second->pos() == item->pos(); });
    };
    while (covered()) item->setPos(item->pos() + QPointF(BlockItem::kGrid, BlockItem::kGrid));
    clearSelection();
    item->setSelected(true);
    for (QGraphicsView* view : views()) view->ensureVisible(item);
}

void SchematicScene::addText(const QString& markdown, const QPointF& position) {
    placeNote({markdown, {}, QRectF(0, 0, 360, 0)}, position);
}

bool SchematicScene::addImage(const QByteArray& file, const QPointF& position) {
    const QImage image = NoteItem::readImage(file);
    if (image.isNull()) return false;
    QSizeF size = image.size();
    const QSizeF largest = frameRect().size() / 2;
    if (size.width() > largest.width() || size.height() > largest.height()) size.scale(largest, Qt::KeepAspectRatio);
    placeNote({{}, file, QRectF(QPointF(0, 0), size)}, position);
    return true;
}

void SchematicScene::setText(int id, const QString& markdown) { noteItems_.at(id)->setMarkdown(markdown); }

void SchematicScene::removeNote(int id) {
    delete noteItems_.at(id);
    noteItems_.erase(id);
    cell_.notes.erase(id);
}

// The handlers of these signals may delete the item.
void SchematicScene::contextMenuEvent(QGraphicsSceneContextMenuEvent* event) {
    event->accept();
    for (QGraphicsItem* item : items(event->scenePos())) {
        if (auto* graph = qgraphicsitem_cast<GraphItem*>(item)) return emit graphMenuRequested(graph->id(), event->screenPos());
        if (auto* note = qgraphicsitem_cast<NoteItem*>(item)) return emit noteMenuRequested(note->id(), event->screenPos());
    }
    if (items(event->scenePos()).isEmpty()) emit sheetMenuRequested(event->scenePos(), event->screenPos());
}

void SchematicScene::selectBlock(int blockId) {
    const auto it = blockItems_.find(blockId);
    if (it == blockItems_.end()) return;
    clearSelection();
    it->second->setSelected(true);
    for (QGraphicsView* view : views()) view->ensureVisible(it->second);
}

void SchematicScene::addBlockItem(Block* block) {
    auto* item = new BlockItem(block);
    addItem(item);
    blockItems_[block->id()] = item;
}

void SchematicScene::addWireItem(const Connection& c) {
    BlockItem* from = blockItems_.at(c.fromBlock);
    BlockItem* to = blockItems_.at(c.toBlock);
    auto* wire = new WireItem(from->port(c.start()), to->port(c.end()), c.id);
    from->addWire(wire);
    to->addWire(wire);
    addItem(wire);
    wireItems_[c.id] = wire;
}

void SchematicScene::removeWireItem(int connectionId, bool removeFromCircuit) {
    auto it = wireItems_.find(connectionId);
    if (it != wireItems_.end()) {
        WireItem* wire = it->second;
        wire->from()->owner()->removeWire(wire);  // unregister before deleting
        wire->to()->owner()->removeWire(wire);
        wireItems_.erase(it);
        delete wire;  // QGraphicsItem destructor removes it from the scene
    }
    if (removeFromCircuit) circuit_.removeConnection(connectionId);
}

void SchematicScene::removeBlockItem(int blockId) {
    emit blockSelected(nullptr);  // the editor must not keep a dangling pointer
    std::vector<int> attached;
    for (const Connection& c : circuit_.connections()) {
        if (c.fromBlock == blockId || c.toBlock == blockId) attached.push_back(c.id);
    }
    for (int id : attached) removeWireItem(id, true);
    delete blockItems_.at(blockId);
    blockItems_.erase(blockId);
    circuit_.removeBlock(blockId);
}

void SchematicScene::deleteSelection() {
    std::vector<int> wires, blocks, graphs, notes;
    for (QGraphicsItem* item : selectedItems()) {
        if (auto* w = qgraphicsitem_cast<WireItem*>(item)) wires.push_back(w->connectionId());
        if (auto* b = qgraphicsitem_cast<BlockItem*>(item)) blocks.push_back(b->block()->id());
        if (auto* g = qgraphicsitem_cast<GraphItem*>(item)) graphs.push_back(g->id());
        if (auto* n = qgraphicsitem_cast<NoteItem*>(item)) notes.push_back(n->id());
    }
    for (int id : graphs) removeGraph(id);
    for (int id : notes) removeNote(id);
    for (int id : wires) removeWireItem(id, true);
    for (int id : blocks) removeBlockItem(id);
    if (!wires.empty() || !blocks.empty()) emit circuitEdited();
}

void SchematicScene::selectAll() {
    for (QGraphicsItem* item : items()) item->setSelected(true);
}

QByteArray SchematicScene::copySelection() const {
    std::set<int> blocks;
    QJsonArray graphs, notes;
    QRectF area;
    for (QGraphicsItem* item : selectedItems()) {
        if (auto* b = qgraphicsitem_cast<BlockItem*>(item)) blocks.insert(b->block()->id());
        else if (auto* g = qgraphicsitem_cast<GraphItem*>(item)) graphs.append(cell_.graphs.at(g->id()).toJson());
        else if (auto* n = qgraphicsitem_cast<NoteItem*>(item)) notes.append(cell_.notes.at(n->id()).toJson());
        else continue;
        area |= item->sceneBoundingRect();
    }
    if (area.isNull()) return {};
    const QPointF centre = area.center();
    return QJsonDocument(QJsonObject{{"circuit", circuit_.toJson(blocks)}, {"graphs", graphs}, {"notes", notes},
                                     {"x", centre.x()}, {"y", centre.y()}}).toJson(QJsonDocument::Compact);
}

bool SchematicScene::paste(const QByteArray& copied, const QPointF& position) {
    const QJsonObject o = QJsonDocument::fromJson(copied).object();
    QPointF offset = position - QPointF(o["x"].toDouble(), o["y"].toDouble());
    offset = QPointF(std::round(offset.x() / BlockItem::kGrid), std::round(offset.y() / BlockItem::kGrid)) * BlockItem::kGrid;
    auto isCovered = [&] {  // pasted twice at the same place
        const QJsonArray blocks = o["circuit"]["blocks"].toArray();
        return std::any_of(blocks.begin(), blocks.end(), [&](const QJsonValue& v) {
            const QPointF p = QPointF(v["x"].toDouble(), v["y"].toDouble()) + offset;
            return std::any_of(circuit_.blocks().begin(), circuit_.blocks().end(), [&](const auto& b) { return QLineF(b->position(), p).length() < BlockItem::kGrid; });
        });
    };
    while (isCovered()) offset += QPointF(2 * BlockItem::kGrid, 2 * BlockItem::kGrid);

    std::set<int> known;
    for (const Connection& c : circuit_.connections()) known.insert(c.id);
    const std::vector<int> blocks = circuit_.insertCopies(o["circuit"].toObject(), offset);
    QList<QGraphicsItem*> added;
    for (int id : blocks) {
        addBlockItem(circuit_.block(id));
        added << blockItems_.at(id);
    }
    for (const Connection& c : circuit_.connections()) {
        if (!known.count(c.id)) addWireItem(c);
    }
    for (const QJsonValue& v : o["graphs"].toArray()) {
        Project::Graph graph = Project::Graph::fromJson(v.toObject());
        graph.rect.translate(offset);
        const int id = cell_.addGraph(graph);
        addGraphItem(id);
        added << graphItems_.at(id);
    }
    for (const QJsonValue& v : o["notes"].toArray()) {
        Project::Note note = Project::Note::fromJson(v.toObject());
        note.rect.translate(offset);
        const int id = cell_.addNote(note);
        addNoteItem(id);
        added << noteItems_.at(id);
    }
    if (added.isEmpty()) return false;
    clearSelection();
    for (QGraphicsItem* item : added) item->setSelected(true);
    if (!blocks.empty()) emit circuitEdited();
    if (!o["graphs"].toArray().isEmpty()) emit graphsEdited();
    return true;
}

void SchematicScene::restore(const QJsonObject& cell) {
    std::set<int> selected;
    for (QGraphicsItem* item : selectedItems()) {
        if (auto* b = qgraphicsitem_cast<BlockItem*>(item)) selected.insert(b->block()->id());
    }
    clearItems();  // they point into the circuit
    const QJsonObject displays = cell_.displays;
    cell_.readDrawing(cell);
    cell_.displays = displays;
    circuit_.fromJson(cell["circuit"].toObject(), nullptr);  // from our own toJson()
    rebuild();
    sheetChanged();
    for (int id : selected) {
        if (const auto it = blockItems_.find(id); it != blockItems_.end()) it->second->setSelected(true);
    }
}

/// Removes all graphics items without touching the circuit.
void SchematicScene::clearItems() {
    emit blockSelected(nullptr);
    for (const auto& [id, wire] : wireItems_) delete wire;
    for (const auto& [id, item] : blockItems_) delete item;
    for (const auto& [id, item] : graphItems_) delete item;
    for (const auto& [id, item] : noteItems_) delete item;
    wireItems_.clear();
    blockItems_.clear();
    graphItems_.clear();
    noteItems_.clear();
}

void SchematicScene::rebuild() {
    clearItems();
    for (const auto& block : circuit_.blocks()) addBlockItem(block.get());
    for (const Connection& c : circuit_.connections()) addWireItem(c);
    for (const auto& [id, graph] : cell_.graphs) addGraphItem(id);
    for (const auto& [id, note] : cell_.notes) addNoteItem(id);
}

void SchematicScene::refreshBlocks() {
    for (int id : circuit_.pruneConnections()) removeWireItem(id, false);  // ports that vanished
    for (const auto& [id, item] : blockItems_) item->syncPorts();
    update();
}

void SchematicScene::onSelectionChanged() {
    QList<Block*> blocks;
    for (QGraphicsItem* item : selectedItems()) {
        if (auto* b = qgraphicsitem_cast<BlockItem*>(item)) blocks << b->block();
    }
    emit blockSelected(blocks.size() == 1 ? blocks.first() : nullptr);
}

// ---- Wire drawing interaction ---------------------------------------------------

PortItem* SchematicScene::portAt(const QPointF& scenePos) const {
    const qreal r = circuit_.level() == CellLevel::Circuit ? 7.0 : 0.5;  // component pins are drawn small
    for (QGraphicsItem* item : items(QRectF(scenePos - QPointF(r, r), QSizeF(2 * r, 2 * r)))) {
        if (auto* port = qgraphicsitem_cast<PortItem*>(item)) return port;
    }
    return nullptr;
}

PortItem* SchematicScene::wireEndAt(const QPointF& scenePos) const {
    for (QGraphicsItem* item : items(scenePos)) {
        if (auto* wire = qgraphicsitem_cast<WireItem*>(item); wire && wire->connectionId() >= 0) return wire->from();
    }
    return nullptr;
}

void SchematicScene::mousePressEvent(QGraphicsSceneMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        PortItem* port = portAt(event->scenePos());
        if (port) {  // start dragging a new wire, from an output (green) or from an input (blue)
            pendingWire_ = new WireItem(port, nullptr, -1);
            pendingWire_->setFreeEnd(event->scenePos());
            addItem(pendingWire_);
            event->accept();
            return;
        }
    }
    QGraphicsScene::mousePressEvent(event);
}

void SchematicScene::mouseMoveEvent(QGraphicsSceneMouseEvent* event) {
    if (pendingWire_) {
        pendingWire_->setFreeEnd(event->scenePos());
        event->accept();
        return;
    }
    QGraphicsScene::mouseMoveEvent(event);
}

void SchematicScene::mouseReleaseEvent(QGraphicsSceneMouseEvent* event) {
    if (pendingWire_) {
        PortItem* start = pendingWire_->from();
        PortItem* target = portAt(event->scenePos());
        delete pendingWire_;
        pendingWire_ = nullptr;
        if (!target && circuit_.level() == CellLevel::Circuit) target = wireEndAt(event->scenePos());  // a wire can also end on another wire
        if (target && target != start) joinPins(start->pin(), target->pin());  // in any order; the circuit knows what can be joined
        event->accept();
        return;
    }
    QGraphicsScene::mouseReleaseEvent(event);
}

void SchematicScene::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) {
    if (items(event->scenePos()).isEmpty() && titleBlockRect().contains(event->scenePos())) {
        emit titleBlockActivated();
        event->accept();
        return;
    }
    for (QGraphicsItem* item : items(event->scenePos())) {
        if (auto* b = qgraphicsitem_cast<BlockItem*>(item)) {
            event->accept();
            emit blockActivated(b->block());  // may replace the scene shown in the view
            return;
        }
        if (auto* g = qgraphicsitem_cast<GraphItem*>(item)) {
            event->accept();
            if (g->isOnTitle(event->scenePos())) emit graphRenameRequested(g->id());
            else emit graphActivated(g->display());
            return;
        }
        if (auto* n = qgraphicsitem_cast<NoteItem*>(item); n && !n->isImage()) {
            event->accept();
            emit textActivated(n->id());
            return;
        }
    }
    QGraphicsScene::mouseDoubleClickEvent(event);
}

// ---- Drawing: sheet, grid, frame, title block -------------------------------------

void SchematicScene::drawBackground(QPainter* painter, const QRectF& rect) {
    painter->fillRect(rect, QColor("#b8bdc2"));  // the "desk" around the paper
    const QRectF sheet = sheetRect();
    painter->fillRect(sheet.translated(6, 6), QColor(0, 0, 0, 40));  // soft shadow
    painter->fillRect(sheet, Qt::white);
    drawSheet(painter, rect);
    drawTitleBlock(painter);
}

void SchematicScene::drawSheet(QPainter* p, const QRectF& exposed) {
    const QRectF sheet = sheetRect(), frame = frameRect();
    p->setRenderHint(QPainter::Antialiasing, false);

    // Engineering grid: a dot every 20 px (5 mm), a cross every 100 px (25 mm).
    const qreal grid = BlockItem::kGrid;
    const QRectF area = exposed.intersected(frame);
    p->setPen(QPen(QColor("#b0b6bc"), 1.2));
    for (qreal x = std::ceil(area.left() / grid) * grid; x <= area.right(); x += grid) {
        for (qreal y = std::ceil(area.top() / grid) * grid; y <= area.bottom(); y += grid) {
            p->drawPoint(QPointF(x, y));
        }
    }
    p->setPen(QPen(QColor("#8b939a"), 1.0));
    for (qreal x = std::ceil(area.left() / 100.0) * 100.0; x <= area.right(); x += 100.0) {
        for (qreal y = std::ceil(area.top() / 100.0) * 100.0; y <= area.bottom(); y += 100.0) {
            p->drawLine(QPointF(x - 3, y), QPointF(x + 3, y));
            p->drawLine(QPointF(x, y - 3), QPointF(x, y + 3));
        }
    }

    // Double border with zone references.
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setPen(QPen(QColor("#222"), 1.0));
    p->setBrush(Qt::NoBrush);
    p->drawRect(sheet.adjusted(10, 10, -10, -10));
    p->setPen(QPen(QColor("#222"), 1.6));
    p->drawRect(frame);

    const int columns = std::max(1, static_cast<int>(std::lround(frame.width() / kZoneSize)));
    const int rows = std::max(1, static_cast<int>(std::lround(frame.height() / kZoneSize)));
    p->setFont(pixelFont(12));
    p->setPen(QPen(QColor("#222"), 1.0));
    for (int c = 0; c < columns; ++c) {
        const qreal x0 = frame.left() + frame.width() * c / columns, x1 = frame.left() + frame.width() * (c + 1) / columns;
        if (c > 0) {
            p->drawLine(QPointF(x0, sheet.top() + 10), QPointF(x0, frame.top()));
            p->drawLine(QPointF(x0, frame.bottom()), QPointF(x0, sheet.bottom() - 10));
        }
        const QString label = QString::number(c + 1);
        p->drawText(QRectF(x0, sheet.top() + 10, x1 - x0, kFrameMargin - 10), Qt::AlignCenter, label);
        p->drawText(QRectF(x0, frame.bottom(), x1 - x0, kFrameMargin - 10), Qt::AlignCenter, label);
    }
    for (int r = 0; r < rows; ++r) {
        const qreal y0 = frame.top() + frame.height() * r / rows, y1 = frame.top() + frame.height() * (r + 1) / rows;
        if (r > 0) {
            p->drawLine(QPointF(sheet.left() + 10, y0), QPointF(frame.left(), y0));
            p->drawLine(QPointF(frame.right(), y0), QPointF(sheet.right() - 10, y0));
        }
        const QString label = QString(QChar('A' + r));
        p->drawText(QRectF(sheet.left() + 10, y0, kFrameMargin - 10, y1 - y0), Qt::AlignCenter, label);
        p->drawText(QRectF(frame.right(), y0, kFrameMargin - 10, y1 - y0), Qt::AlignCenter, label);
    }
}

void SchematicScene::drawTitleBlock(QPainter* p) {
    const QRectF tb = titleBlockRect();
    const SheetInfo& s = cell_.sheet;
    p->setRenderHint(QPainter::Antialiasing, true);
    p->fillRect(tb, Qt::white);
    p->setPen(QPen(QColor("#222"), 1.6));
    p->setBrush(Qt::NoBrush);
    p->drawRect(tb);

    // Layout: title / company+author / cell+date+revision+sheet / comment.
    const qreal r1 = 44, r2 = 34, r3 = 34;
    const qreal y1 = tb.top() + r1, y2 = y1 + r2, y3 = y2 + r3;
    p->setPen(QPen(QColor("#222"), 1.0));
    p->drawLine(QPointF(tb.left(), y1), QPointF(tb.right(), y1));
    p->drawLine(QPointF(tb.left(), y2), QPointF(tb.right(), y2));
    p->drawLine(QPointF(tb.left(), y3), QPointF(tb.right(), y3));
    p->drawLine(QPointF(tb.center().x(), y1), QPointF(tb.center().x(), y2));
    const qreal x1 = tb.left() + 190, x2 = x1 + 120, x3 = x2 + 80;
    for (qreal x : {x1, x2, x3}) p->drawLine(QPointF(x, y2), QPointF(x, y3));

    auto field = [&](const QRectF& r, const QString& label, const QString& value, int valuePx, bool bold = false) {
        p->setPen(QColor("#777"));
        p->setFont(pixelFont(9));
        p->drawText(r.adjusted(5, 2, -3, 0), Qt::AlignTop | Qt::AlignLeft, label);
        p->setPen(Qt::black);
        p->setFont(pixelFont(valuePx, bold));
        p->drawText(r.adjusted(7, 12, -4, -2), Qt::AlignVCenter | Qt::AlignLeft, value);
    };
    field(QRectF(tb.left(), tb.top(), tb.width(), r1), "Title", s.title.isEmpty() ? cell_.name : s.title, 20, true);
    field(QRectF(tb.left(), y1, tb.width() / 2, r2), "Company", s.company.isEmpty() ? "RF-Forge" : s.company, 13);
    field(QRectF(tb.center().x(), y1, tb.width() / 2, r2), "Author", s.author, 13);
    field(QRectF(tb.left(), y2, x1 - tb.left(), r3), "Cell", cell_.name, 13);
    field(QRectF(x1, y2, x2 - x1, r3), "Date", s.date, 13);
    field(QRectF(x2, y2, x3 - x2, r3), "Rev", s.revision, 13);
    field(QRectF(x3, y2, tb.right() - x3, r3), "Sheet", QString("%1 / %2").arg(sheetIndex_).arg(sheetTotal_), 13);

    p->setPen(QColor("#777"));
    p->setFont(pixelFont(9));
    p->drawText(QRectF(tb.left() + 5, y3 + 2, 100, 12), Qt::AlignTop | Qt::AlignLeft, "Comment");
    p->setPen(Qt::black);
    p->setFont(pixelFont(11));
    p->drawText(QRectF(tb.left() + 7, y3 + 14, tb.width() - 14, tb.bottom() - y3 - 16),
                Qt::AlignTop | Qt::AlignLeft | Qt::TextWordWrap, s.comment);
}

}  // namespace rf
