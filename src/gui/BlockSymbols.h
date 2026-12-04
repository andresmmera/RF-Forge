#pragma once
/// \file BlockSymbols.h
/// \brief The schematic symbols of all block types: drawing, colours and icons.
/// \ingroup gui
///
/// One place defines how a block looks, so the schematic, the ribbon and the
/// PDF report always agree.

#include <QColor>
#include <QIcon>
#include <QPainter>
#include <QRectF>
#include <QSize>

#include "core/Block.h"

namespace rf::BlockSymbols {

/// \brief Pastel fill colour of a block kind.
QColor fillColor(Block::Kind kind);

/// \brief Draws the line symbol (amplifier triangle, mixer circle-X, ...) into `rect`
/// with the painter's current pen.
void drawSymbol(QPainter* painter, Block::Kind kind, const QRectF& rect);

/// \brief A ribbon icon: coloured rounded tile with the symbol.
QIcon icon(Block::Kind kind, const QSize& size);

}  // namespace rf::BlockSymbols
