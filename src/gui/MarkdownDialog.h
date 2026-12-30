#pragma once
/// \file MarkdownDialog.h
/// \brief Small markdown editor for the text blocks of a sheet.
/// \ingroup gui

#include <QDialog>

class QPlainTextEdit;

namespace rf {

/// \brief Dialog with the markdown source, formatting buttons and a live preview.
class MarkdownDialog : public QDialog {
    Q_OBJECT
public:
    explicit MarkdownDialog(const QString& markdown, QWidget* parent = nullptr);

    /// \brief The edited text.
    QString markdown() const;

private:
    /// Puts `before` and `after` around the selection, or removes them if they are there.
    void wrap(const QString& before, const QString& after);
    /// Puts a prefix before every selected line, or removes it if all of them have it. "1. " counts up.
    void prefixLines(const QString& prefix);
    /// Inserts paragraphs of their own, with `selected` selected to be typed over.
    void insertBlock(const QString& text, const QString& selected);

    QPlainTextEdit* source_;
};

}  // namespace rf
