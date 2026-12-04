#pragma once
/// \file SheetDialog.h
/// \brief Dialog that edits a cell's paper size and title block fields.
/// \ingroup gui

#include <QDialog>

#include "core/SheetInfo.h"

class QComboBox;
class QLineEdit;
class QPlainTextEdit;

namespace rf {

/// \brief Dialog for the paper size and title block fields.
class SheetDialog : public QDialog {
    Q_OBJECT
public:
    explicit SheetDialog(const SheetInfo& info, QWidget* parent = nullptr);

    /// \brief The edited values (valid after the dialog was accepted).
    SheetInfo result() const;

private:
    QComboBox* size_;
    QLineEdit *title_, *company_, *author_, *revision_, *date_;
    QPlainTextEdit* comment_;
};

}  // namespace rf
