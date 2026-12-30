#pragma once
/// \file PropertyEditor.h
/// Form that edits the name and parameters of the selected block.
/// The form is generated from Block::parameters(), so new blocks and new
/// parameters appear here automatically.

#include <QWidget>

#include "core/Block.h"

class QFormLayout;

namespace rf {

/// \brief Form that edits the selected block (generated from its parameters).
class PropertyEditor : public QWidget {
    Q_OBJECT
public:
    explicit PropertyEditor(QWidget* parent = nullptr);

    /// Shows the editor for `block` (nullptr clears it). Not owned.
    void setBlock(Block* block);
    Block* block() const { return block_; }

signals:
    /// A name ("name") or parameter value was changed by the user; `key` says which.
    void parameterChanged(const QString& key);

private:
    void rebuild();
    QWidget* createEditor(const Parameter& parameter);
    /// Stores a new value; if `rebuildForm`, the form is regenerated because
    /// the change may alter which parameters are visible.
    void commit(const QString& key, const QVariant& value, bool rebuildForm);

    Block* block_ = nullptr;
    QFormLayout* form_;
};

}  // namespace rf
