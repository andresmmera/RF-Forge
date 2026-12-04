#pragma once
/// \file Parameter.h
/// Self-describing, user-editable block parameter.
///
/// Blocks publish their parameters as a list of Parameter objects. The GUI
/// builds the property editor from that list, and the circuit file stores
/// it as key/value pairs, so adding a parameter never requires touching GUI
/// or file-format code.

#include <QString>
#include <QStringList>
#include <QVariant>

namespace rf {

/// \brief One editable block parameter (number, choice or file path).
struct Parameter {
    enum class Type { Number, Choice, FilePath };

    QString key;    ///< Stable identifier (used in files and code).
    QString label;  ///< Text shown in the property editor.
    QString unit;   ///< Suffix shown after numbers (e.g. "dBm", "MHz").
    Type type = Type::Number;
    QVariant value;
    double minimum = 0.0;  ///< Number only.
    double maximum = 0.0;  ///< Number only.
    int decimals = 3;      ///< Number only.
    QStringList choices;   ///< Choice only.
    QString fileFilter;    ///< FilePath only: file-dialog filter, e.g. "Touchstone (*.s2p)".

    static Parameter number(const QString& key, const QString& label, const QString& unit,
                            double value, double minimum, double maximum, int decimals = 3) {
        Parameter p;
        p.key = key; p.label = label; p.unit = unit; p.type = Type::Number;
        p.value = value; p.minimum = minimum; p.maximum = maximum; p.decimals = decimals;
        return p;
    }
    static Parameter choice(const QString& key, const QString& label,
                            const QStringList& choices, const QString& value) {
        Parameter p;
        p.key = key; p.label = label; p.type = Type::Choice;
        p.choices = choices; p.value = value;
        return p;
    }
    static Parameter filePath(const QString& key, const QString& label,
                              const QString& value = QString(), const QString& filter = QString()) {
        Parameter p;
        p.key = key; p.label = label; p.type = Type::FilePath; p.value = value; p.fileFilter = filter;
        return p;
    }
};

}  // namespace rf
