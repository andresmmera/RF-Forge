#include "gui/NoteItem.h"

#include <algorithm>
#include <cmath>

#include <QAbstractTextDocumentLayout>
#include <QBuffer>
#include <QImageReader>
#include <QPaintEngine>
#include <QPainter>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextList>
#include <QTextTable>

#include "gui/Style.h"

namespace rf {
namespace {
constexpr qreal kMinWidth = 60.0;
}

// ---- MarkdownDocument ---------------------------------------------------------------

MarkdownDocument::MarkdownDocument(QObject* parent) : QTextDocument(parent) {
    setDefaultFont(pixelFont(14));
    setUseDesignMetrics(true);  // same line breaks at every zoom and in the PDF
    setUndoRedoEnabled(false);
}

void MarkdownDocument::setText(const QString& markdown) {
    setMarkdown(markdown, MarkdownFeatures(MarkdownDialectGitHub) | MarkdownNoHTML);

    // The importer leaves no space between paragraphs and an empty line after a table.
    for (QTextBlock block = begin(); block.isValid(); block = block.next()) {
        QTextCursor cursor(block);
        if (cursor.currentTable()) continue;
        const QTextBlock next = block.next();
        const bool sameList = block.textList() && next.isValid() && next.textList();
        const bool code = block.blockFormat().hasProperty(QTextFormat::BlockCodeFence);
        const bool sameCode = code && next.isValid() && next.blockFormat().hasProperty(QTextFormat::BlockCodeFence);
        QTextBlockFormat spacing;
        spacing.setTopMargin(0);
        spacing.setBottomMargin(sameCode ? 0 : sameList ? 2 : 7);
        if (block.text().isEmpty() && !code) {
            spacing.setBottomMargin(0);
            spacing.setLineHeight(6, QTextBlockFormat::FixedHeight);
        }
        cursor.mergeBlockFormat(spacing);
    }
    for (QTextFrame* frame : rootFrame()->childFrames()) {
        if (auto* table = qobject_cast<QTextTable*>(frame)) {
            QTextTableFormat format = table->format();
            format.setTopMargin(5);
            table->setFormat(format);
        }
    }
}

QVariant MarkdownDocument::loadResource(int, const QUrl&) { return {}; }

// ---- NoteItem -----------------------------------------------------------------------

NoteItem::NoteItem(int id, Project::Note& note) : SheetItem(note.rect), id_(id), note_(note) {
    if (note.isImage()) {
        setZValue(-3);  // behind everything, so that blocks, graphs and text can be drawn on it
        image_ = readImage(note.image);
    } else {
        setZValue(-1.5);  // behind wires and blocks, on graphs and images
        setMarkdown(note.markdown);
    }
}

QImage NoteItem::readImage(const QByteArray& file) {
    QBuffer buffer;
    buffer.setData(file);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true);
    return reader.read();
}

void NoteItem::setMarkdown(const QString& markdown) {
    note_.markdown = markdown;
    text_.setText(markdown);
    setSize(sizeFor(note_.rect.size()));
    update();
}

QSizeF NoteItem::sizeFor(const QSizeF& wanted) const {
    const qreal width = std::max(kMinWidth, snap(wanted.width()));
    if (isImage()) {
        if (image_.isNull()) return {width, std::max(kMinWidth, snap(wanted.height()))};
        return {width, width * image_.height() / image_.width()};
    }
    text_.setTextWidth(width);
    return {width, std::ceil(text_.size().height())};
}

void NoteItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) {
    if (isImage()) {
        paintImage(p);
    } else {
        QAbstractTextDocumentLayout::PaintContext context;
        context.palette.setColor(QPalette::Text, Qt::black);  // the paper is white in a dark theme too
        p->fillRect(frame(), Qt::white);  // the dots of the grid would disturb the letters
        p->save();
        p->setClipRect(frame(), Qt::IntersectClip);  // a long word or a wide table
        text_.documentLayout()->draw(p, context);
        p->restore();
    }
    paintSelection(p);
}

void NoteItem::paintImage(QPainter* p) {
    const QRectF f = frame();
    if (image_.isNull()) {
        p->setPen(QPen(QColor("#c0392b"), 1.0));
        p->setFont(pixelFont(12));
        p->drawRect(f);
        p->drawText(f, Qt::AlignCenter | Qt::TextWordWrap, "This image cannot be read");
        return;
    }
    p->setRenderHint(QPainter::SmoothPixmapTransform);
    const QTransform t = p->deviceTransform();
    const int width = std::max(1, static_cast<int>(std::lround(f.width() * std::hypot(t.m11(), t.m12()))));
    if (p->paintEngine()->type() != QPaintEngine::Raster || width * 3 > image_.width() * 2) {
        p->drawImage(f, image_);
        return;
    }
    // Much smaller than the original: the painter would skip pixels and break thin lines and letters.
    if (scaled_.width() != width) scaled_ = image_.scaledToWidth(width, Qt::SmoothTransformation);
    p->drawImage(f, scaled_);
}

}  // namespace rf
