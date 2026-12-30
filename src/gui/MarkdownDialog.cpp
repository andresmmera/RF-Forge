#include "gui/MarkdownDialog.h"

#include <algorithm>

#include <QAction>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSplitter>
#include <QTextBlock>
#include <QTextBrowser>
#include <QToolBar>
#include <QVBoxLayout>

#include "gui/NoteItem.h"

namespace rf {

MarkdownDialog::MarkdownDialog(const QString& markdown, QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Text block"));
    resize(820, 480);

    source_ = new QPlainTextEdit(markdown);
    source_->setObjectName("markdownSource");
    source_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    source_->setPlaceholderText(tr("# Title\n\nText with **bold** and *italic*\n\n- a list"));

    auto* preview = new QTextBrowser;
    preview->setObjectName("markdownPreview");
    preview->setOpenLinks(false);
    QPalette paper = preview->palette();  // like the sheet, also in a dark theme
    paper.setColor(QPalette::Base, Qt::white);
    paper.setColor(QPalette::Text, Qt::black);
    preview->setPalette(paper);
    auto* document = new MarkdownDocument(preview);
    preview->setDocument(document);

    auto* bar = new QToolBar;
    auto add = [&](const QString& text, const QString& tip, const QKeySequence& key, auto action) {
        QAction* a = bar->addAction(text, this, action);
        a->setShortcut(key);
        a->setToolTip(key.isEmpty() ? tip : tip + " (" + key.toString(QKeySequence::NativeText) + ")");
        return a;
    };
    QAction* bold = add(tr("B"), tr("Bold"), QKeySequence::Bold, [this] { wrap("**", "**"); });
    QAction* italic = add(tr("I"), tr("Italic"), QKeySequence::Italic, [this] { wrap("*", "*"); });
    QFont font = bar->font();
    font.setBold(true);
    bold->setFont(font);
    font.setBold(false);
    font.setItalic(true);
    italic->setFont(font);
    add(tr("Code"), tr("Fixed-width text"), {}, [this] { wrap("`", "`"); });
    bar->addSeparator();
    add(tr("Heading"), tr("Heading (more # for a smaller one)"), {}, [this] { prefixLines("# "); });
    add(tr("• List"), tr("Bulleted list"), {}, [this] { prefixLines("- "); });
    add(tr("1. List"), tr("Numbered list"), {}, [this] { prefixLines("1. "); });
    add(tr("Table"), tr("Insert a table"), {}, [this] {
        insertBlock("| Parameter | Value |\n|-----------|-------|\n| Gain      | 20 dB |", "Parameter");
    });

    auto* panes = new QSplitter;
    panes->addWidget(source_);
    panes->addWidget(preview);
    panes->setSizes({400, 400});
    panes->setChildrenCollapsible(false);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    add(tr("OK"), tr("Accept the text"), QKeySequence(Qt::CTRL | Qt::Key_Return), [ok = buttons->button(QDialogButtonBox::Ok)] { ok->click(); })
        ->setVisible(false);  // shortcut only: Enter makes a new line

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(bar);
    layout->addWidget(panes, 1);
    layout->addWidget(buttons);

    auto refresh = [this, document, ok = buttons->button(QDialogButtonBox::Ok)] {
        document->setText(source_->toPlainText());
        ok->setEnabled(!source_->toPlainText().trimmed().isEmpty());  // an empty block would be invisible on the sheet
    };
    connect(source_, &QPlainTextEdit::textChanged, this, refresh);
    refresh();
    source_->moveCursor(QTextCursor::End);
    source_->setFocus();
}

QString MarkdownDialog::markdown() const { return source_->toPlainText(); }

void MarkdownDialog::wrap(const QString& before, const QString& after) {
    QTextCursor c = source_->textCursor();
    const QString all = source_->toPlainText();
    const int start = c.selectionStart(), end = c.selectionEnd();
    const int b = static_cast<int>(before.size()), a = static_cast<int>(after.size());
    bool marked = start >= b && all.mid(start - b, b) == before && all.mid(end, a) == after;
    if (before == "*") {  // one or three stars are italic, two are bold
        int stars = 0;
        while (stars < 3 && start - stars > 0 && all.mid(start - stars - 1, 1) == "*" && all.mid(end + stars, 1) == "*") ++stars;
        marked = stars % 2 == 1;
    }
    const QString text = all.mid(start, end - start);
    if (marked) {
        c.setPosition(start - b);
        c.setPosition(end + a, QTextCursor::KeepAnchor);
    }
    c.insertText(marked ? text : before + text + after);
    const int first = marked ? start - b : start + b;  // keep the text selected, or the cursor between the marks
    c.setPosition(first);
    c.setPosition(first + static_cast<int>(text.size()), QTextCursor::KeepAnchor);
    source_->setTextCursor(c);
    source_->setFocus();
}

void MarkdownDialog::prefixLines(const QString& prefix) {
    static const QRegularExpression numbered("^\\d+\\. ");
    const bool numbers = prefix == "1. ";
    auto prefixLength = [&](const QString& line) {
        if (numbers) return static_cast<int>(numbered.match(line).capturedLength());
        return line.startsWith(prefix) ? static_cast<int>(prefix.size()) : 0;
    };
    QTextCursor c = source_->textCursor();
    const QTextBlock first = source_->document()->findBlock(c.selectionStart());
    const int last = source_->document()->findBlock(c.selectionEnd()).blockNumber();
    bool all = true;
    for (QTextBlock line = first; line.isValid() && line.blockNumber() <= last; line = line.next()) all = all && prefixLength(line.text()) > 0;

    c.beginEditBlock();
    int number = 1;
    for (QTextBlock line = first; line.isValid() && line.blockNumber() <= last; line = line.next()) {
        QTextCursor edit(line);
        edit.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor, prefixLength(line.text()));
        edit.insertText(all ? QString() : numbers ? QString("%1. ").arg(number++) : prefix);
    }
    c.endEditBlock();
    source_->setFocus();
}

void MarkdownDialog::insertBlock(const QString& text, const QString& selected) {
    QTextCursor c = source_->textCursor();
    c.beginEditBlock();
    c.setPosition(c.selectionEnd());
    c.movePosition(QTextCursor::EndOfBlock);
    if (!c.block().text().isEmpty()) c.insertText("\n\n");
    const int start = c.position();
    c.insertText(text + "\n");
    c.endEditBlock();
    c.setPosition(start + static_cast<int>(text.indexOf(selected)));
    c.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor, static_cast<int>(selected.size()));
    source_->setTextCursor(c);
    source_->setFocus();
}

}  // namespace rf
