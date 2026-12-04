#include "dsp/Touchstone.h"

#include <algorithm>
#include <stdexcept>

#include <QFile>
#include <QRegularExpression>

#include "core/Units.h"

namespace rf {

Touchstone Touchstone::load(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        throw std::runtime_error("cannot open S-parameter file: " + path.toStdString());
    }
    int ports = 0;
    const QRegularExpressionMatch m =
        QRegularExpression(R"(\.s(\d+)p$)", QRegularExpression::CaseInsensitiveOption).match(path);
    if (m.hasMatch()) ports = m.captured(1).toInt();
    try {
        return parse(QString::fromUtf8(file.readAll()), ports);
    } catch (const std::exception& e) {
        throw std::runtime_error(path.toStdString() + ": " + e.what());
    }
}

Touchstone Touchstone::parse(const QString& text, int portCount) {
    Touchstone t;
    t.ports_ = portCount;
    double unit = 1e9;  // default GHz
    enum class Format { MA, DB, RI } format = Format::MA;
    bool optionSeen = false;
    std::vector<double> numbers;

    for (QString line : text.split('\n')) {
        const int comment = line.indexOf('!');
        if (comment >= 0) line.truncate(comment);
        line = line.trimmed();
        if (line.isEmpty()) continue;

        if (line.startsWith('#')) {  // option line (only the first one counts)
            if (optionSeen) continue;
            optionSeen = true;
            const QStringList tokens = line.mid(1).toLower().split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
            for (int i = 0; i < tokens.size(); ++i) {
                const QString& k = tokens[i];
                if (k == "hz") unit = 1.0;
                else if (k == "khz") unit = 1e3;
                else if (k == "mhz") unit = 1e6;
                else if (k == "ghz") unit = 1e9;
                else if (k == "ma") format = Format::MA;
                else if (k == "db") format = Format::DB;
                else if (k == "ri") format = Format::RI;
                else if (k == "r" && i + 1 < tokens.size()) t.z0_ = tokens[++i].toDouble();
                else if (k != "s") throw std::runtime_error("only S-parameter files are supported (option '" + k.toStdString() + "')");
            }
        } else if (line.startsWith('[')) {  // Touchstone 2.0 keyword
            const QStringList parts = line.split(']');
            if (parts.size() >= 2 && parts[0].toLower() == "[number of ports") t.ports_ = parts[1].trimmed().toInt();
        } else {
            for (const QString& token : line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts)) {
                bool ok = false;
                numbers.push_back(token.toDouble(&ok));
                if (!ok) throw std::runtime_error("invalid number '" + token.toStdString() + "'");
            }
        }
    }

    const int n = t.ports_;
    if (n < 1) throw std::runtime_error("cannot tell the number of ports (use a .sNp extension)");
    const std::size_t perRecord = 1 + 2 * static_cast<std::size_t>(n) * n;
    if (numbers.empty() || numbers.size() % perRecord != 0) {
        throw std::runtime_error("data does not match a " + std::to_string(n) + "-port file");
    }
    for (std::size_t i = 0; i < numbers.size(); i += perRecord) {
        std::vector<Complex> matrix(static_cast<std::size_t>(n) * n);
        for (int k = 0; k < n * n; ++k) {
            const double a = numbers[i + 1 + 2 * k], b = numbers[i + 2 + 2 * k];
            Complex v;
            switch (format) {
                case Format::RI: v = Complex(a, b); break;
                case Format::MA: v = std::polar(a, b * kPi / 180.0); break;
                case Format::DB: v = std::polar(std::pow(10.0, a / 20.0), b * kPi / 180.0); break;
            }
            // Two-port files list S11 S21 S12 S22; larger files are row-major.
            const int row = (n == 2) ? k % 2 : k / n;
            const int col = (n == 2) ? k / 2 : k % n;
            matrix[static_cast<std::size_t>(row) * n + col] = v;
        }
        const double f = numbers[i] * unit;
        if (!t.freq_.empty() && f <= t.freq_.back()) throw std::runtime_error("frequencies must increase");
        t.freq_.push_back(f);
        t.data_.push_back(std::move(matrix));
    }
    return t;
}

Complex Touchstone::at(double f, int row, int col) const {
    const std::size_t idx = static_cast<std::size_t>(row) * ports_ + col;
    if (freq_.size() == 1 || f <= freq_.front()) return data_.front()[idx];
    if (f >= freq_.back()) return data_.back()[idx];
    const std::size_t hi = static_cast<std::size_t>(std::upper_bound(freq_.begin(), freq_.end(), f) - freq_.begin());
    const std::size_t lo = hi - 1;
    const double w = (f - freq_[lo]) / (freq_[hi] - freq_[lo]);
    return (1.0 - w) * data_[lo][idx] + w * data_[hi][idx];
}

TwoPort Touchstone::twoPortAt(double f) const {
    if (ports_ < 2) throw std::runtime_error("a one-port file cannot describe a through block");
    TwoPort t;
    t.s11 = at(f, 0, 0);
    t.s12 = at(f, 0, 1);
    t.s21 = at(f, 1, 0);
    t.s22 = at(f, 1, 1);
    return t;
}

}  // namespace rf
