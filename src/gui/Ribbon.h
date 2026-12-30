#pragma once
/// \file Ribbon.h
/// \brief Tabbed ribbon with the block symbols, built from the block catalog.
/// \ingroup gui
///
/// Every registered block type appears automatically on its ribbon page and
/// group (see BlockFactory::catalog()). Clicking a button asks the main window
/// to add that block to the current schematic.

#include <QTabWidget>
#include <QVector>

#include "core/Block.h"

class QIcon;
class QToolButton;

namespace rf {

/// \brief Tabbed ribbon of block symbols built from BlockFactory::catalog().
class Ribbon : public QTabWidget {
    Q_OBJECT
public:
    explicit Ribbon(QWidget* parent = nullptr);

    /// \brief Shows the pages with the blocks of a cell level.
    void setLevel(CellLevel level);

signals:
    /// The user clicked a block button.
    void blockRequested(const QString& typeName);
    /// The user clicked a graph button; `type` is the first word of the display names it can show.
    void graphRequested(const QString& type);
    /// The user clicked the button that adds a text block.
    void textRequested();
    /// The user clicked the button that pastes the image of the clipboard.
    void imageRequested();

private:
    static QToolButton* makeButton(const QIcon& icon, QString label, const QString& tooltip);

    QVector<CellLevel> pageLevels_;
};

}  // namespace rf
