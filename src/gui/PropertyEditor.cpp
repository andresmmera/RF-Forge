#include "gui/PropertyEditor.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QTimer>
#include <QToolButton>

#include "gui/Platform.h"

namespace rf {

PropertyEditor::PropertyEditor(QWidget* parent) : QWidget(parent), form_(new QFormLayout(this)) {
    form_->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    rebuild();
}

void PropertyEditor::setBlock(Block* block) {
    block_ = block;
    rebuild();
}

void PropertyEditor::rebuild() {
    while (form_->rowCount() > 0) form_->removeRow(0);  // also deletes the row widgets
    if (!block_) {
        auto* hint = new QLabel(tr("Select a block to edit its properties.\n\n"
                                   "Drag from a green output port to a blue input port to wire blocks. "
                                   "Connect a Scope to any output to plot the spectrum there.\n\n"
                                   "In a circuit-level cell, drag from pin to pin (or to a wire), and press R to "
                                   "rotate the selected components."));
        hint->setWordWrap(true);
        form_->addRow(hint);
        return;
    }

    block_->updateChoices();
    auto* nameEdit = new QLineEdit(block_->name());
    connect(nameEdit, &QLineEdit::textEdited, this, [this](const QString& text) {
        block_->setName(text);
        emit parameterChanged("name");
    });
    form_->addRow(tr("Name"), nameEdit);

    for (const Parameter& p : block_->parameters()) {
        if (block_->shouldShowParameter(p.key)) form_->addRow(p.label, createEditor(p));
    }
}

QWidget* PropertyEditor::createEditor(const Parameter& p) {
    const QString key = p.key;  // copied: lambdas outlive this reference
    switch (p.type) {
        case Parameter::Type::Number: {
            auto* box = new QDoubleSpinBox;
            box->setRange(p.minimum, p.maximum);
            box->setDecimals(p.decimals);
            box->setSuffix(p.unit.isEmpty() ? QString() : " " + p.unit);
            box->setValue(p.value.toDouble());
            box->setKeyboardTracking(false);
            box->setStepType(QAbstractSpinBox::AdaptiveDecimalStepType);
            connect(box, &QDoubleSpinBox::valueChanged, this,
                    [this, key](double v) { commit(key, v, false); });
            return box;
        }
        case Parameter::Type::Choice: {
            auto* combo = new QComboBox;
            combo->addItems(p.choices);
            combo->setCurrentText(p.value.toString());
            connect(combo, &QComboBox::currentTextChanged, this,
                    [this, key](const QString& t) { commit(key, t, true); });
            return combo;
        }
        case Parameter::Type::FilePath: {
            auto* container = new QWidget;
            auto* layout = new QHBoxLayout(container);
            layout->setContentsMargins(0, 0, 0, 0);
            auto* edit = new QLineEdit(p.value.toString());
            auto* browse = new QToolButton;
            browse->setText("…");
            layout->addWidget(edit);
            layout->addWidget(browse);
            connect(edit, &QLineEdit::editingFinished, this,
                    [this, key, edit] { commit(key, edit->text(), false); });
            const QString filter = p.fileFilter;
            connect(browse, &QToolButton::clicked, this, [this, key, edit, filter] {
                const QPointer<QLineEdit> field = edit;  // another block may be selected meanwhile
                platform::openFile(this, tr("Select file"), filter, [this, key, field](const QString& path) {
                    if (!field) return;
                    field->setText(path);
                    commit(key, path, false);
                });
            });
            return container;
        }
    }
    return new QWidget;
}

void PropertyEditor::commit(const QString& key, const QVariant& value, bool rebuildForm) {
    if (!block_) return;
    block_->setParameter(key, value);
    emit parameterChanged(key);
    // Deferred: we may be inside a signal of a widget that rebuild() deletes.
    if (rebuildForm) QTimer::singleShot(0, this, &PropertyEditor::rebuild);
}

}  // namespace rf
