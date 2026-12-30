#pragma once
/// \file NoteItem.h
/// \brief Text blocks and images placed on a schematic sheet.
/// \ingroup gui

#include <QImage>
#include <QTextDocument>

#include "core/Project.h"
#include "gui/SheetItem.h"

namespace rf {

/// \brief Formatted text made from markdown (GitHub dialect: headings, lists, tables, code...).
///
/// HTML is shown as plain text and pictures inside the text are not loaded, so a project file from
/// somebody else cannot reach files or servers.
class MarkdownDocument : public QTextDocument {
public:
    explicit MarkdownDocument(QObject* parent = nullptr);
    void setText(const QString& markdown);

protected:
    QVariant loadResource(int type, const QUrl& name) override;
};

/// \brief Item that shows a Project::Note, either its text or its image.
///
/// The user sets the width; the height follows from the text or from the proportions of the image.
class NoteItem : public SheetItem {
public:
    enum { Type = UserType + 5 };

    /// \param note  The model; must outlive the item.
    NoteItem(int id, Project::Note& note);

    int type() const override { return Type; }
    int id() const { return id_; }
    /// \brief Decodes an image file, turned upright if it is a photo. Null if it cannot be read.
    static QImage readImage(const QByteArray& file);
    bool isImage() const { return note_.isImage(); }
    /// \brief Replaces the text of a text block.
    void setMarkdown(const QString& markdown);

    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;

protected:
    QSizeF sizeFor(const QSizeF& wanted) const override;

private:
    void paintImage(QPainter* painter);

    int id_;
    Project::Note& note_;
    mutable MarkdownDocument text_;  ///< Its line width changes to measure the height.
    QImage image_;
    QImage scaled_;  ///< Smooth reduced copy for the current zoom.
};

}  // namespace rf
