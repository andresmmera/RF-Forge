#pragma once
/// \file Ribbon.h
/// \brief Tabbed ribbon with the block symbols, built from the block catalog.
/// \ingroup gui
///
/// Every registered block type appears automatically on its ribbon page and
/// group (see BlockFactory::catalog()). Clicking a button asks the main window
/// to add that block to the current schematic.

#include <QTabWidget>

namespace rf {

/// \brief Tabbed ribbon of block symbols built from BlockFactory::catalog().
class Ribbon : public QTabWidget {
    Q_OBJECT
public:
    explicit Ribbon(QWidget* parent = nullptr);

signals:
    /// The user clicked a block button.
    void blockRequested(const QString& typeName);
};

}  // namespace rf
