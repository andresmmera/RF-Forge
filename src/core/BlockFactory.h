#pragma once
/// \file BlockFactory.h
/// \brief Creates blocks from their type name and describes the block catalog.
/// \ingroup core

#include <memory>
#include <vector>

#include <QString>
#include <QStringList>

#include "core/Block.h"

namespace rf::BlockFactory {

/// \brief Catalog entry: where a block type appears in the ribbon, and its help text.
struct CatalogEntry {
    QString typeName;
    Block::Kind kind;
    QString ribbonTab;    ///< Ribbon page ("Sources & Gain", "Passive", ...).
    QString ribbonGroup;  ///< Group heading inside the page.
    QString tooltip;
    CellLevel level = CellLevel::System;  ///< Cells in which the block can be placed.
};

/// \brief All block types in ribbon order.
const std::vector<CatalogEntry>& catalog();

/// \brief Names of all registered block types, in catalog order.
QStringList typeNames();

/// \brief Creates a block (with its S-parameter file parameters), or nullptr if the type is unknown.
std::unique_ptr<Block> create(const QString& typeName, int id);

}  // namespace rf::BlockFactory
