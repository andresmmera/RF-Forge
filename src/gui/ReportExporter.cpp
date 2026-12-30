#include "gui/ReportExporter.h"

#include <algorithm>
#include <cmath>
#include <numeric>

#include <QDateTime>
#include <QFile>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>

#include "blocks/ScopeBlock.h"
#include "dsp/ChannelMeasurement.h"
#include "gui/SParamView.h"
#include "gui/SchematicScene.h"
#include "gui/SmithChart.h"
#include "gui/SpectrumPlot.h"
#include "gui/Style.h"

namespace rf {
namespace {

QString db(double v, int decimals = 2) {
    if (std::isnan(v)) return "out of span";
    return std::isinf(v) ? QString("∞") : QString::number(v, 'f', decimals);
}

/// Page layout helper: a cursor that flows text, tables and widgets over A4 landscape pages (150 dpi).
class Report {
public:
    Report(QPdfWriter& writer, const QString& project) : writer_(writer), painter_(&writer), project_(project) {
        page_ = QRect(0, 0, writer.width(), writer.height());
        content_ = page_.adjusted(70, 95, -70, -85);
        y_ = content_.top();
        drawChrome();
    }

    QPainter& painter() { return painter_; }
    const QRect& content() const { return content_; }
    int y() const { return y_; }
    int remaining() const { return content_.bottom() - y_; }

    void newPage() {
        writer_.newPage();
        ++pageNumber_;
        y_ = content_.top();
        drawChrome();
    }
    void gap(int px) { y_ += px; }

    /// Heading (big, bold) followed by a thin rule.
    void heading(const QString& text, int px = 38) {
        painter_.setFont(pixelFont(px, true));
        painter_.setPen(Qt::black);
        painter_.drawText(QRect(content_.left(), y_, content_.width(), px + 12), Qt::AlignLeft | Qt::AlignVCenter, text);
        y_ += px + 16;
        painter_.setPen(QPen(QColor("#888"), 1.5));
        painter_.drawLine(content_.left(), y_ - 6, content_.right(), y_ - 6);
        y_ += 8;
    }

    /// Wrapped paragraph; returns after advancing the cursor.
    void paragraph(const QString& text, int px = 21, bool bold = false, const QColor& color = Qt::black) {
        const QFont font = pixelFont(px, bold);
        painter_.setFont(font);
        painter_.setPen(color);
        const QRect box = QFontMetrics(font).boundingRect(QRect(0, 0, content_.width(), 100000), Qt::TextWordWrap, text);
        if (box.height() > remaining()) newPage();
        painter_.drawText(QRect(content_.left(), y_, content_.width(), box.height()), Qt::AlignLeft | Qt::TextWordWrap, text);
        y_ += box.height() + 8;
    }

    /// Table with wrapped cells; repeats the header on every page.
    void table(const QStringList& headers, const std::vector<int>& widths, const std::vector<QStringList>& rows,
               int px = 18, const std::vector<bool>& rightAligned = {}) {
        const QFont font = pixelFont(px), bold = pixelFont(px, true);
        const QFontMetrics fm(font);
        const int pad = 6;
        auto align = [&](std::size_t i) {
            return (i < rightAligned.size() && rightAligned[i]) ? Qt::AlignRight : Qt::AlignLeft;
        };
        auto rowHeight = [&](const QStringList& cells) {
            int h = 0;
            for (int i = 0; i < cells.size(); ++i) {
                h = std::max(h, fm.boundingRect(QRect(0, 0, widths[i] - 2 * pad, 100000), Qt::TextWordWrap, cells[i]).height());
            }
            return h + 2 * pad;
        };
        auto drawHeader = [&] {
            const int h = px + 2 * pad;
            painter_.fillRect(QRect(content_.left(), y_, std::accumulate(widths.begin(), widths.end(), 0), h), QColor("#e3e7ea"));
            painter_.setFont(bold);
            painter_.setPen(Qt::black);
            int x = content_.left();
            for (int i = 0; i < headers.size(); ++i) {
                painter_.drawText(QRect(x + pad, y_, widths[i] - 2 * pad, h), align(i) | Qt::AlignVCenter, headers[i]);
                x += widths[i];
            }
            y_ += h;
        };
        const int total = std::accumulate(widths.begin(), widths.end(), 0);
        if (remaining() < 3 * (px + 2 * pad)) newPage();
        drawHeader();
        for (const QStringList& cells : rows) {
            const int h = rowHeight(cells);
            if (h > remaining()) {
                newPage();
                drawHeader();
            }
            painter_.setFont(font);
            painter_.setPen(Qt::black);
            int x = content_.left();
            for (int i = 0; i < cells.size(); ++i) {
                painter_.drawText(QRect(x + pad, y_ + pad, widths[i] - 2 * pad, h - pad), align(i) | Qt::AlignTop | Qt::TextWordWrap, cells[i]);
                x += widths[i];
            }
            y_ += h;
            painter_.setPen(QPen(QColor("#c9ced2"), 1));
            painter_.drawLine(content_.left(), y_, content_.left() + total, y_);
        }
        y_ += 14;
    }

    /// Renders a widget (vector graphics) into `target`, keeping its aspect ratio.
    void widget(QWidget& w, const QSize& baseSize, const QRect& target) {
        w.resize(baseSize);
        w.ensurePolished();
        const double s = std::min(target.width() / double(baseSize.width()), target.height() / double(baseSize.height()));
        painter_.save();
        painter_.translate(target.topLeft());
        painter_.scale(s, s);
        w.render(&painter_);
        painter_.restore();
    }

private:
    void drawChrome() {
        painter_.setPen(QColor("#555"));
        painter_.setFont(pixelFont(19));
        painter_.drawText(QRect(70, 30, page_.width() - 140, 34), Qt::AlignLeft | Qt::AlignVCenter,
                          "RF-Forge  ·  " + project_);
        painter_.drawText(QRect(70, 30, page_.width() - 140, 34), Qt::AlignRight | Qt::AlignVCenter,
                          QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm"));
        painter_.setPen(QPen(QColor("#aaa"), 1.2));
        painter_.drawLine(70, 70, page_.width() - 70, 70);
        painter_.drawLine(70, page_.height() - 62, page_.width() - 70, page_.height() - 62);
        painter_.setPen(QColor("#555"));
        painter_.drawText(QRect(70, page_.height() - 58, page_.width() - 140, 34), Qt::AlignRight | Qt::AlignVCenter,
                          QString("Page %1").arg(pageNumber_));
    }

    QPdfWriter& writer_;
    QPainter painter_;
    QString project_;
    QRect page_, content_;
    int y_ = 0;
    int pageNumber_ = 1;
};

QString paramText(const Block& b) {
    QStringList parts;
    for (const Parameter& p : b.parameters()) {
        if (!b.shouldShowParameter(p.key)) continue;
        QString value = p.value.toString();
        if (p.type == Parameter::Type::Number) value = QString::number(p.value.toDouble(), 'g', 8) + (p.unit.isEmpty() ? "" : " " + p.unit);
        if (p.type == Parameter::Type::FilePath && value.isEmpty()) continue;
        parts << p.label + ": " + value;
    }
    return parts.join("   ·   ");
}

void writeCover(Report& r, const QString& project, const std::vector<ReportCellData>& cells) {
    r.gap(40);
    r.paragraph("RF System Report", 64, true);
    r.paragraph(project, 40, false, QColor("#2c3e50"));
    r.gap(20);
    r.paragraph("Generated " + QDateTime::currentDateTime().toString("dddd d MMMM yyyy, hh:mm"), 22, false, QColor("#555"));
    r.gap(30);
    r.heading("Contents", 30);
    std::vector<QStringList> rows;
    int index = 1;
    for (const ReportCellData& d : cells) {
        int scopes = 0;
        for (const auto& b : d.cell->circuit.blocks()) scopes += b->kind() == Block::Kind::Scope;
        const SheetInfo& s = d.cell->sheet;
        rows.push_back({QString::number(index++), d.cell->name, s.title.isEmpty() ? d.cell->name : s.title, s.author,
                        s.revision, s.date, QString::number(d.cell->circuit.blocks().size()), QString::number(scopes)});
    }
    r.table({"#", "Cell", "Title", "Author", "Rev", "Date", "Blocks", "Scopes"}, {60, 250, 450, 300, 90, 190, 110, 110}, rows, 20,
            {false, false, false, false, false, false, true, true});
    r.paragraph("For every cell the report contains the schematic sheet, the table of blocks and parameters, the cascade budget "
                "(gain, noise figure, intercept points) of each signal path, one page per scope with its spectrum and the "
                "channel power / ACLR measurements, and the plots of the network and noise figure analyzers.", 20, false, QColor("#444"));
}

void writeSchematic(Report& r, const ReportCellData& d, int number) {
    r.newPage();
    r.heading(QString("%1. %2 — schematic").arg(number).arg(d.cell->name), 30);
    d.scene->clearSelection();
    const QRectF sheet = d.scene->sheetRect();
    const QRect area(r.content().left(), r.y(), r.content().width(), r.remaining());
    r.painter().save();
    d.scene->render(&r.painter(), QRectF(area), sheet, Qt::KeepAspectRatio);
    r.painter().restore();
}

void writeBlocks(Report& r, const ReportCellData& d, int number) {
    r.newPage();
    r.heading(QString("%1. %2 — blocks and parameters").arg(number).arg(d.cell->name), 30);
    std::vector<QStringList> rows;
    for (const auto& b : d.cell->circuit.blocks()) rows.push_back({b->name(), b->typeName(), paramText(*b)});
    r.table({"Block", "Type", "Parameters"}, {260, 200, 1100}, rows, 17);

    std::vector<QStringList> wires;
    for (const Connection& c : d.cell->circuit.connections()) {
        const Block* from = d.cell->circuit.block(c.fromBlock);
        const Block* to = d.cell->circuit.block(c.toBlock);
        auto pinName = [](const Block* b, const Pin& p) { return b->name() + " : " + (p.isOutput ? b->outputName(p.index) : b->inputName(p.index)); };
        wires.push_back({pinName(from, c.start()), pinName(to, c.end())});
    }
    if (!wires.empty()) {
        r.gap(10);
        r.paragraph("Connections", 24, true);
        const bool circuit = d.cell->circuit.level() == CellLevel::Circuit;
        r.table(circuit ? QStringList{"Pin", "Pin"} : QStringList{"From", "To"}, {700, 700}, wires, 17);
    }
}

void writeCascades(Report& r, const ReportCellData& d, int number) {
    const bool any = std::any_of(d.cascades.begin(), d.cascades.end(), [](const CascadeResult& c) { return !c.stages.empty(); });
    if (!any) return;
    r.newPage();
    r.heading(QString("%1. %2 — cascade budget").arg(number).arg(d.cell->name), 30);
    r.paragraph("Gain, noise figure (Friis) and output-referred intercept points, cumulated stage by stage along the "
                "path from the source to each scope. Σ = cumulative up to and including the stage.", 19, false, QColor("#444"));
    for (const CascadeResult& c : d.cascades) {
        if (c.stages.empty()) continue;  // scope wired directly to the source: nothing to tabulate
        r.paragraph(QString("%1  →  %2     input noise floor %3 dBm/Hz").arg(c.sourceName, c.scopeName).arg(c.inputNoiseDbmPerHz, 0, 'f', 1), 22, true);
        std::vector<QStringList> rows;
        for (const CascadeStage& s : c.stages) {
            rows.push_back({s.name, s.type, QString::number(s.frequencyHz / 1e6, 'g', 8), db(s.spec.gainDb), db(s.spec.noiseFigureDb),
                            db(s.cumGainDb), db(s.cumNoiseFigureDb), db(s.cumOip3Dbm, 1), db(s.cumOp1dBDbm, 1)});
        }
        r.table({"Stage", "Type", "f (MHz)", "Gain (dB)", "NF (dB)", "Σ Gain (dB)", "Σ NF (dB)", "Σ OIP3 (dBm)", "Σ OP1dB (dBm)"},
                {260, 170, 120, 130, 120, 150, 140, 170, 190}, rows, 17, {false, false, true, true, true, true, true, true, true});
    }
}

/// Same trace colours as the main window (chosen by block id).
QColor traceColorFor(int blockId) {
    static const QList<QColor> colors = {"#1f77b4", "#d62728", "#2ca02c", "#ff7f0e", "#9467bd", "#8c564b", "#e377c2", "#17becf"};
    return colors[blockId % colors.size()];
}

/// One overview page per spectrum display that shows more than one scope: all its traces on one plot,
/// followed by the channel measurements of those scopes (the display is chosen in each Scope's properties).
void writeDisplays(Report& r, const ReportCellData& d, int number) {
    std::map<QString, std::vector<const ScopeBlock*>> groups;
    for (const auto& block : d.cell->circuit.blocks()) {
        const auto* scope = dynamic_cast<const ScopeBlock*>(block.get());
        if (scope && scope->isShown() && d.spectra.count(block->id())) groups[scope->displayName()].push_back(scope);
    }
    for (const auto& [display, scopes] : groups) {
        if (scopes.size() < 2) continue;
        r.newPage();
        r.heading(QString("%1. %2 — %3 (all traces)").arg(number).arg(d.cell->name, display), 30);
        QVector<SpectrumPlot::Trace> traces;
        std::vector<QStringList> rows;
        for (const ScopeBlock* scope : scopes) {
            const Spectrum& spectrum = d.spectra.at(scope->id());
            traces.append({scope->id(), scope->name(), spectrum, traceColorFor(scope->id()), {}});
            const ChannelPlan plan = scope->channelPlan();
            if (!plan.enabled) continue;
            for (const ChannelResult& c : measureChannels(spectrum, plan).channels) {
                rows.push_back({scope->name(), c.label, QString::number(c.centerHz / 1e6, 'f', 3), db(c.powerDbm), c.isMain ? QString("—") : db(c.aclrDb)});
            }
        }
        SpectrumPlot plot;
        plot.setTraces(traces);
        const int height = std::min(r.remaining() - (rows.empty() ? 40 : 330), 660);
        r.widget(plot, QSize(1100, 480), QRect(r.content().left(), r.y(), r.content().width(), std::max(300, height)));
        r.gap(std::max(300, height) + 12);
        if (!rows.empty()) {
            r.table({"Scope", "Channel", "Center (MHz)", "Power (dBm)", "ACLR (dB)"}, {520, 220, 240, 220, 200}, rows, 17, {false, false, true, true, true});
        }
    }
}

void writeScopes(Report& r, const ReportCellData& d, int number) {
    static const QList<QColor> colors = {"#1f77b4", "#d62728", "#2ca02c", "#ff7f0e", "#9467bd", "#8c564b", "#e377c2", "#17becf"};
    for (const auto& block : d.cell->circuit.blocks()) {
        const auto* scope = dynamic_cast<const ScopeBlock*>(block.get());
        if (!scope) continue;
        const auto it = d.spectra.find(block->id());
        if (it == d.spectra.end()) continue;

        r.newPage();
        r.heading(QString("%1. %2 — %3  [%4]").arg(number).arg(d.cell->name, block->name(), scope->displayName()), 30);

        SpectrumPlot::Trace trace{block->id(), block->name(), it->second, colors[block->id() % colors.size()], {}};
        const ChannelPlan plan = scope->channelPlan();
        ChannelMeasurement measurement;
        if (plan.enabled) {
            measurement = measureChannels(it->second, plan);
            for (const ChannelResult& c : measurement.channels) {
                if (c.inSpan) trace.bands.append({c.centerHz - c.bandwidthHz / 2, c.centerHz + c.bandwidthHz / 2, c.isMain,
                                                  c.isMain ? QString("CH") : c.label});
            }
        }
        SpectrumPlot plot;
        plot.setTraces({trace});
        const int plotHeight = std::min(r.remaining() - 330, 640);
        r.widget(plot, QSize(1100, 480), QRect(r.content().left(), r.y(), r.content().width(), std::max(300, plotHeight)));
        r.gap(std::max(300, plotHeight) + 12);

        const Spectrum& s = it->second;
        const std::size_t peak = peakBin(s);
        r.paragraph(QString("Resolution bandwidth %1 kHz   ·   peak %2 dBm at %3 MHz   ·   span %4 MHz")
                        .arg(s.binWidthHz / 1e3, 0, 'f', 2)
                        .arg(s.powerDbm[peak], 0, 'f', 1)
                        .arg(s.freqHz[peak] / 1e6, 0, 'f', 3)
                        .arg((s.freqHz.back() - s.freqHz.front()) / 1e6, 0, 'f', 1), 19, false, QColor("#444"));
        if (plan.enabled) {
            std::vector<QStringList> rows;
            for (const ChannelResult& c : measurement.channels) {
                rows.push_back({c.label, QString::number(c.centerHz / 1e6, 'f', 3), QString::number(c.bandwidthHz / 1e6, 'f', 3),
                                db(c.powerDbm), c.isMain ? QString("—") : db(c.aclrDb)});
            }
            r.table({"Channel", "Center (MHz)", "Bandwidth (MHz)", "Power (dBm)", "ACLR (dB)"}, {260, 240, 260, 240, 240}, rows, 19,
                    {false, true, true, true, true});
        }
    }
}

void writeNetwork(Report& r, const ReportCellData& d, int number) {
    if (!d.network || d.network->sweeps.empty()) return;
    static const QList<QColor> colors = {"#1f77b4", "#d62728", "#2ca02c", "#ff7f0e", "#9467bd", "#8c564b", "#e377c2", "#17becf", "#bcbd22"};
    for (const SParamSweep& sweep : d.network->sweeps) {
        r.newPage();
        r.heading(QString("%1. %2 — S-parameters (%3)").arg(number).arg(d.cell->name, sweep.analyzerName), 30);
        QVector<SpectrumPlot::Trace> traces;
        QVector<SmithChart::Curve> curves;
        for (int p = 0; p < sweep.ports * sweep.ports; ++p) {
            const int row = p % sweep.ports + 1, column = p / sweep.ports + 1;
            const std::vector<Complex>& values = sweep.s(row, column);
            SpectrumPlot::Trace t;
            t.id = p;
            t.label = QString("S%1%2").arg(row).arg(column);
            t.color = colors[p % colors.size()];
            t.spectrum.freqHz = sweep.freqHz;
            t.spectrum.binWidthHz = sweep.freqHz.size() > 1 ? sweep.freqHz[1] - sweep.freqHz[0] : 1.0;
            for (const Complex& v : values) t.spectrum.powerDbm.push_back(20.0 * std::log10(std::max(std::abs(v), 1e-6)));
            traces.append(t);
            if (row == column) curves.append({t.label, t.color, sweep.freqHz, values});
        }
        SpectrumPlot plot;
        plot.setYAxis("dB", "Magnitude (dB)", true);
        plot.setTraces(traces);
        SmithChart smith;
        smith.setCurves(curves);
        const int h = std::min(r.remaining() - 120, 720);
        const int plotW = r.content().width() * 62 / 100;
        r.widget(plot, QSize(900, 560), QRect(r.content().left(), r.y(), plotW, h));
        r.widget(smith, QSize(560, 560), QRect(r.content().left() + plotW + 20, r.y(), r.content().width() - plotW - 20, h));
        r.gap(h + 12);

        // Key numbers of the sweep.
        if (sweep.ports < 2) continue;
        const std::vector<Complex>&s11 = sweep.s(1, 1), &s21 = sweep.s(2, 1);
        std::size_t best = 0;
        double worstReturn = 1e9, bestReturn = -1e9;
        for (std::size_t i = 0; i < sweep.freqHz.size(); ++i) {
            if (std::abs(s21[i]) > std::abs(s21[best])) best = i;
            const double rl = -20.0 * std::log10(std::max(std::abs(s11[i]), 1e-6));
            worstReturn = std::min(worstReturn, rl);
            bestReturn = std::max(bestReturn, rl);
        }
        r.paragraph(QString("Sweep %1 – %2 MHz, %3 points   ·   maximum |S21| = %4 dB at %5 MHz   ·   input return loss %6 … %7 dB")
                        .arg(sweep.freqHz.front() / 1e6, 0, 'f', 1)
                        .arg(sweep.freqHz.back() / 1e6, 0, 'f', 1)
                        .arg(sweep.freqHz.size())
                        .arg(20.0 * std::log10(std::abs(s21[best])), 0, 'f', 2)
                        .arg(sweep.freqHz[best] / 1e6, 0, 'f', 1)
                        .arg(worstReturn, 0, 'f', 1)
                        .arg(bestReturn, 0, 'f', 1), 19, false, QColor("#444"));
    }
}

void writeNoise(Report& r, const ReportCellData& d, int number) {
    if (!d.noise) return;
    for (const NoiseSweep& sweep : d.noise->sweeps) {
        r.newPage();
        r.heading(QString("%1. %2 — noise figure (%3)").arg(number).arg(d.cell->name, sweep.analyzerName), 30);
        QVector<SpectrumPlot::Trace> traces;
        for (int gain = 0; gain < 2; ++gain) {
            SpectrumPlot::Trace t;
            t.id = gain;
            t.label = gain ? "Gain" : "Noise figure";
            t.color = QColor(gain ? "#1f77b4" : "#d62728");
            t.spectrum.freqHz = sweep.freqHz;
            t.spectrum.binWidthHz = sweep.freqHz[1] - sweep.freqHz[0];
            t.spectrum.powerDbm = gain ? sweep.gainDb : sweep.noiseFigureDb;
            traces.append(t);
        }
        SpectrumPlot plot;
        plot.setYAxis("dB", "Noise figure and gain (dB)", true);
        plot.setTraces(traces);
        const int h = std::min(r.remaining() - 120, 720);
        r.widget(plot, QSize(1300, 560), QRect(r.content().left(), r.y(), r.content().width(), h));
        r.gap(h + 12);

        const auto best = std::min_element(sweep.noiseFigureDb.begin(), sweep.noiseFigureDb.end()) - sweep.noiseFigureDb.begin();
        const auto i = static_cast<std::size_t>(best);
        r.paragraph(QString("Sweep %1 – %2 MHz, %3 points   ·   lowest noise figure %4 dB (%5 K) at %6 MHz, with a gain of %7 dB")
                        .arg(sweep.freqHz.front() / 1e6, 0, 'f', 1)
                        .arg(sweep.freqHz.back() / 1e6, 0, 'f', 1)
                        .arg(sweep.freqHz.size())
                        .arg(sweep.noiseFigureDb[i], 0, 'f', 2)
                        .arg(noiseTemperatureK(sweep.noiseFigureDb[i]), 0, 'f', 0)
                        .arg(sweep.freqHz[i] / 1e6, 0, 'f', 1)
                        .arg(sweep.gainDb[i], 0, 'f', 2), 19, false, QColor("#444"));
    }
}

}  // namespace

bool exportPdfReport(const QString& path, const QString& projectName, const std::vector<ReportCellData>& cells, QString* error) {
    {   // QPdfWriter does not report open errors, so check that the file can be created.
        QFile probe(path);
        if (!probe.open(QIODevice::WriteOnly)) {
            if (error) *error = "Cannot write " + path;
            return false;
        }
    }
    QPdfWriter writer(path);
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setPageOrientation(QPageLayout::Landscape);
    writer.setPageMargins(QMarginsF(0, 0, 0, 0), QPageLayout::Millimeter);
    writer.setResolution(150);
    writer.setTitle("RF System Report - " + projectName);
    writer.setCreator("RF-Forge");

    Report report(writer, projectName);
    writeCover(report, projectName, cells);
    int number = 1;
    for (const ReportCellData& d : cells) {
        writeSchematic(report, d, number);
        writeBlocks(report, d, number);
        writeCascades(report, d, number);
        writeDisplays(report, d, number);
        writeScopes(report, d, number);
        writeNetwork(report, d, number);
        writeNoise(report, d, number);
        ++number;
    }
    return true;
}

}  // namespace rf
