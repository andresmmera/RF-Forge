#pragma once
/// \file SheetInfo.h
/// \brief Drawing-sheet metadata of a cell: paper size and title block fields.
/// \ingroup core

#include <QDate>
#include <QJsonObject>
#include <QString>

namespace rf {

/// \brief Fields of the title block printed in the corner of every schematic sheet.
struct SheetInfo {
    QString size = "A3";   ///< "A4", "A3", "A2" or "A1" (landscape).
    QString title;         ///< Drawing title (empty: the cell name is used).
    QString company;
    QString author;
    QString revision = "1.0";
    QString date = QDate::currentDate().toString(Qt::ISODate);
    QString comment;

    QJsonObject toJson() const {
        return QJsonObject{{"size", size}, {"title", title}, {"company", company}, {"author", author},
                           {"revision", revision}, {"date", date}, {"comment", comment}};
    }
    static SheetInfo fromJson(const QJsonObject& o) {
        SheetInfo s;
        s.size = o["size"].toString(s.size);
        s.title = o["title"].toString();
        s.company = o["company"].toString();
        s.author = o["author"].toString();
        s.revision = o["revision"].toString(s.revision);
        s.date = o["date"].toString(s.date);
        s.comment = o["comment"].toString();
        return s;
    }
};

}  // namespace rf
