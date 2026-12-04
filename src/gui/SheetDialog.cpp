#include "gui/SheetDialog.h"

#include <QComboBox>
#include <QDate>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace rf {

SheetDialog::SheetDialog(const SheetInfo& info, QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Sheet properties"));
    auto* form = new QFormLayout;

    size_ = new QComboBox;
    size_->addItems({"A4", "A3", "A2", "A1"});
    size_->setCurrentText(info.size);
    form->addRow(tr("Paper size (landscape)"), size_);

    title_ = new QLineEdit(info.title);
    title_->setPlaceholderText(tr("(empty: the cell name)"));
    form->addRow(tr("Title"), title_);
    company_ = new QLineEdit(info.company);
    form->addRow(tr("Company"), company_);
    author_ = new QLineEdit(info.author);
    form->addRow(tr("Author"), author_);
    revision_ = new QLineEdit(info.revision);
    form->addRow(tr("Revision"), revision_);

    date_ = new QLineEdit(info.date);
    auto* today = new QPushButton(tr("Today"));
    connect(today, &QPushButton::clicked, this, [this] { date_->setText(QDate::currentDate().toString(Qt::ISODate)); });
    auto* dateRow = new QHBoxLayout;
    dateRow->addWidget(date_);
    dateRow->addWidget(today);
    form->addRow(tr("Date"), dateRow);

    comment_ = new QPlainTextEdit(info.comment);
    comment_->setFixedHeight(80);
    form->addRow(tr("Comment"), comment_);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(buttons);
    setMinimumWidth(420);
}

SheetInfo SheetDialog::result() const {
    SheetInfo s;
    s.size = size_->currentText();
    s.title = title_->text();
    s.company = company_->text();
    s.author = author_->text();
    s.revision = revision_->text();
    s.date = date_->text();
    s.comment = comment_->toPlainText();
    return s;
}

}  // namespace rf
