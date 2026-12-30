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

/// \brief Draws the symbol of a circuit-level element with pins, centred on (0, 0), at schematic size.
/// Lines are drawn with the painter's current pen.
void drawElement(QPainter* p, const Block& element);

/// \brief Position of a pin of a circuit-level element relative to the centre of its symbol. Always
/// on the 20 px grid.
QPointF elementPin(const Block& element, bool isOutput, int index);

/// \brief Half the height of the symbol of a circuit-level element.
qreal elementHalfHeight(const Block& element);

/// \brief Draws the line symbol (amplifier triangle, mixer circle-X, ...) into `rect`
/// with the painter's current pen.
void drawSymbol(QPainter* painter, Block::Kind kind, const QRectF& rect);

/// \brief A ribbon icon: coloured rounded tile with the symbol.
QIcon icon(Block::Kind kind, const QSize& size);

}  // namespace rf::BlockSymbols
