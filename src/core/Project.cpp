#include "core/Project.h"

#include <QJsonArray>

namespace rf {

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

Project::Cell& Project::addCell(const QString& name) {
    cells_.push_back(std::make_unique<Cell>());
    cells_.back()->name = uniqueName(name);
    return *cells_.back();
}

Project::Cell& Project::duplicateCell(int index) {
    const QJsonObject circuit = cell(index).circuit.toJson();
    const QString base = cell(index).name + " copy";
    Cell& copy = addCell(base);
    copy.sheet = cell(index).sheet;
    copy.displays = cell(index).displays;
    copy.circuit.fromJson(circuit, nullptr);  // round-trips data we just produced
    return copy;
}

void Project::removeCell(int index) { cells_.erase(cells_.begin() + index); }

bool Project::renameCell(int index, const QString& name) {
    if (name.isEmpty() || isNameTaken(name, index)) return false;
    cell(index).name = name;
    return true;
}

QJsonObject Project::toJson() const {
    QJsonArray cellArray;
    for (const auto& c : cells_) {
        QJsonObject o{{"name", c->name}, {"sheet", c->sheet.toJson()}, {"circuit", c->circuit.toJson()}};
        if (!c->displays.isEmpty()) o["displays"] = c->displays;
        cellArray.append(o);
    }
    return QJsonObject{{"version", 2},
                       {"name", name_},
                       {"settings", settings},
                       {"cells", cellArray}};
}

bool Project::fromJson(const QJsonObject& root, QString* error) {
    cells_.clear();
    settings = QJsonObject();

    if (root.contains("cells")) {  // project file
        name_ = root["name"].toString("Untitled");
        settings = root["settings"].toObject();
        for (const QJsonValue& v : root["cells"].toArray()) {
            const QJsonObject o = v.toObject();
            Cell& c = addCell(o["name"].toString());
            if (o.contains("sheet")) c.sheet = SheetInfo::fromJson(o["sheet"].toObject());
            c.displays = o["displays"].toObject();
            if (!c.circuit.fromJson(o["circuit"].toObject(), error)) {
                cells_.clear();
                return false;
            }
        }
    } else if (root.contains("blocks")) {  // legacy single-circuit file
        name_ = "Untitled";
        Cell& c = addCell("Cell 1");
        if (!c.circuit.fromJson(root, error)) {
            cells_.clear();
            return false;
        }
    } else {
        if (error) *error = "Not an RF-Forge project file.";
        return false;
    }
    if (cells_.empty()) addCell("Cell 1");  // a project always has at least one cell
    return true;
}

}  // namespace rf
