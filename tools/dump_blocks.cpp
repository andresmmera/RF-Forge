// Prints the block catalog (ports, parameters, defaults) as JSON.
// Used by docs/build_docs.py so the HTML block reference is always generated from the real code.
//
// Usage: dump_blocks > docs/blocks.json

#include <cstdio>

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "core/BlockFactory.h"

using namespace rf;

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QJsonArray blocks;
    for (const auto& entry : BlockFactory::catalog()) {
        auto block = BlockFactory::create(entry.typeName, 1);
        QJsonArray params;
        for (const Parameter& p : block->parameters()) {
            QJsonObject o{{"key", p.key}, {"label", p.label}, {"unit", p.unit}, {"default", QJsonValue::fromVariant(p.value)}};
            switch (p.type) {
                case Parameter::Type::Number:
                    o["type"] = "number"; o["min"] = p.minimum; o["max"] = p.maximum;
                    break;
                case Parameter::Type::Choice:
                    o["type"] = "choice"; o["choices"] = QJsonArray::fromStringList(p.choices);
                    break;
                case Parameter::Type::FilePath:
                    o["type"] = "file";
                    break;
            }
            params.append(o);
        }
        blocks.append(QJsonObject{{"type", entry.typeName}, {"tab", entry.ribbonTab}, {"group", entry.ribbonGroup},
                                  {"tooltip", entry.tooltip}, {"inputs", block->inputCount()}, {"outputs", block->outputCount()},
                                  {"parameters", params}});
    }
    std::fputs(QJsonDocument(blocks).toJson().constData(), stdout);
    return 0;
}
