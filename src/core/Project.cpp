#include "core/Project.h"

#include <QJsonArray>

#include "blocks/CellBlock.h"
#include "blocks/CircuitElements.h"

namespace rf {

Project::Project() : library_(std::make_unique<Library>()) {}

const Circuit* Project::Library::circuitCell(const QString& name) const {
    for (const auto& c : cells) {
        if (c->name == name && c->circuit.level() == CellLevel::Circuit) return &c->circuit;
    }
    return nullptr;
}

QStringList Project::Library::circuitCellNames() const {
    QStringList names;
    for (const auto& c : cells) {
        if (c->circuit.level() == CellLevel::Circuit) names << c->name;
    }
    return names;
}

int Project::Cell::addGraph(const Graph& graph) {
    const int id = graphs.empty() ? 1 : graphs.rbegin()->first + 1;
    graphs[id] = graph;
    return id;
}

bool Project::isNameTaken(const QString& name, int ignoreIndex) const {
    for (int i = 0; i < cellCount(); ++i) {
        if (i != ignoreIndex && cell(i).name == name) return true;
    }
    return false;
}

QString Project::uniqueName(const QString& base) const {
    if (!base.isEmpty() && !isNameTaken(base)) return base;
    const QString stem = base.isEmpty() ? QString("Cell") : base;
    for (int n = base.isEmpty() ? 1 : 2;; ++n) {  // "Cell 1", "Cell 2", ... / "<base> 2", ...
        const QString candidate = QString("%1 %2").arg(stem).arg(n);
        if (!isNameTaken(candidate)) return candidate;
    }
}

Project::Cell& Project::addCell(const QString& name, CellLevel level) {
    auto cell = std::make_unique<Cell>();
    cell->name = uniqueName(name);
    cell->circuit.setLevel(level);
    cell->circuit.setCellLibrary(library_.get());
    library_->cells.push_back(std::move(cell));
    return *library_->cells.back();
}

Project::Cell& Project::addCircuitCell(const QString& name) {
    Cell& cell = addCell(name, CellLevel::Circuit);
    Circuit& c = cell.circuit;
    for (int number : {1, 2}) {
        Block* port = c.addBlock(PortElement::kTypeName, QPointF(number == 1 ? 200 : 800, 300));
        port->setName(QString("P%1").arg(number));
        port->setParameter("port", number);
        port->setRotation(number == 1 ? 0 : 180);
    }
    c.addBlock(SweepElement::kTypeName, QPointF(160, 100))->setName("Sweep");
    c.addBlock(NonlinearElement::kTypeName, QPointF(360, 100))->setName("Nonlinear");
    return cell;
}

Project::Cell& Project::duplicateCell(int index) {
    const QJsonObject circuit = cell(index).circuit.toJson();
    const QString base = cell(index).name + " copy";
    Cell& copy = addCell(base);
    copy.sheet = cell(index).sheet;
    copy.displays = cell(index).displays;
    copy.graphs = cell(index).graphs;
    copy.circuit.fromJson(circuit, nullptr);  // round-trips data we just produced
    return copy;
}

void Project::removeCell(int index) { library_->cells.erase(library_->cells.begin() + index); }

bool Project::renameCell(int index, const QString& name) {
    if (name.isEmpty() || isNameTaken(name, index)) return false;
    const QString old = cell(index).name;
    cell(index).name = name;
    if (cell(index).circuit.level() == CellLevel::Circuit) {
        for (const auto& c : library_->cells) {
            for (const auto& b : c->circuit.blocks()) {
                if (b->kind() == Block::Kind::Cell && b->text("cell") == old) b->setParameter("cell", name);
            }
        }
    }
    return true;
}

QStringList Project::usersOfCell(int index) const {
    QStringList users;
    if (cell(index).circuit.level() != CellLevel::Circuit) return users;
    for (const auto& c : library_->cells) {
        for (const auto& b : c->circuit.blocks()) {
            if (b->kind() == Block::Kind::Cell && b->text("cell") == cell(index).name) users << c->name + " / " + b->name();
        }
    }
    return users;
}

QJsonObject Project::toJson() const {
    QJsonArray cellArray;
    for (const auto& c : library_->cells) {
        QJsonObject o{{"name", c->name}, {"sheet", c->sheet.toJson()}, {"circuit", c->circuit.toJson()}};
        if (!c->displays.isEmpty()) o["displays"] = c->displays;
        QJsonArray graphs;
        for (const auto& [id, g] : c->graphs) {
            graphs.append(QJsonObject{{"display", g.display}, {"x", g.rect.x()}, {"y", g.rect.y()},
                                      {"width", g.rect.width()}, {"height", g.rect.height()}});
        }
        if (!graphs.isEmpty()) o["graphs"] = graphs;
        cellArray.append(o);
    }
    return QJsonObject{{"version", 2},
                       {"name", name_},
                       {"settings", settings},
                       {"cells", cellArray}};
}

bool Project::fromJson(const QJsonObject& root, QString* error) {
    auto& cells = library_->cells;
    cells.clear();
    settings = QJsonObject();

    if (root.contains("cells")) {  // project file
        name_ = root["name"].toString("Untitled");
        settings = root["settings"].toObject();
        for (const QJsonValue& v : root["cells"].toArray()) {
            const QJsonObject o = v.toObject();
            Cell& c = addCell(o["name"].toString());
            if (o.contains("sheet")) c.sheet = SheetInfo::fromJson(o["sheet"].toObject());
            c.displays = o["displays"].toObject();
            for (const QJsonValue& g : o["graphs"].toArray()) {
                c.addGraph({g["display"].toString(), QRectF(g["x"].toDouble(), g["y"].toDouble(), g["width"].toDouble(520), g["height"].toDouble(320))});
            }
        }
        // Circuit-level cells first: they define the ports of the blocks that use them.
        const QJsonArray array = root["cells"].toArray();
        for (const bool circuitLevel : {true, false}) {
            for (int i = 0; i < array.size(); ++i) {
                const QJsonObject circuit = array[i].toObject()["circuit"].toObject();
                if ((circuit["level"].toString() == "circuit") != circuitLevel) continue;
                if (!cell(i).circuit.fromJson(circuit, error)) {
                    cells.clear();
                    return false;
                }
            }
        }
    } else if (root.contains("blocks")) {  // legacy single-circuit file
        name_ = "Untitled";
        Cell& c = addCell("Cell 1");
        if (!c.circuit.fromJson(root, error)) {
            cells.clear();
            return false;
        }
    } else {
        if (error) *error = "Not an RF-Forge project file.";
        return false;
    }
    if (cells.empty()) addCell("Cell 1");  // a project always has at least one cell
    return true;
}

}  // namespace rf
