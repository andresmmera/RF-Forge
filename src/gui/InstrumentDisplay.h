#pragma once
/// \file InstrumentDisplay.h
/// \brief Base of the instrument windows: one plot with its own traces, scale and markers.
/// \ingroup gui
///
/// Every display is a top-level window, independent of the main window and of the other
/// displays. It is offered all the traces of the current cell and draws those ticked in its
/// "Traces" list. A trace is ticked by default in the display selected in the properties of its
/// scope / analyzer; the user's own ticks override that, so one trace can be in several displays.
///
/// state() / setState() hold everything the user can set. The main window keeps one state per
/// cell and display, and stores it in the project file.

#include <QColor>
#include <QJsonObject>
#include <QMap>
#include <QString>
#include <QVector>
#include <QWidget>

#include "gui/SpectrumPlot.h"

class QHBoxLayout;
class QListWidget;
class QSplitter;
class QTabWidget;

namespace rf {

/// \brief Instrument window with a plot, scale controls, a trace list and markers.
class InstrumentDisplay : public QWidget {
    Q_OBJECT
public:
    /// The settings of this window; empty when everything is at its default.
    virtual QJsonObject state() const;
    /// Replaces the settings (an empty object restores the defaults). The traces are removed: supply them again.
    virtual void setState(const QJsonObject& state);

    /// Forgets the user's ticks for the traces of a block, which then follow the block's properties again.
    void resetTraceChoice(int blockId);
    /// True if at least one trace is drawn.
    bool hasTraces() const;
    SpectrumPlot* plot() const { return plot_; }
    /// The plot that is visible now, for graphs on the schematic.
    virtual PlotCanvas* visiblePlot() const { return plot_; }

signals:
    void closedByUser();
    /// The user wants a graph of this display on the schematic.
    void placeRequested();

protected:
    /// One line of the trace list.
    struct Entry {
        QString key;  ///< "<block id>" or "<block id>/<parameter>"; identifies the trace in the saved state.
        QString label;
        QColor color;
        bool shownByDefault = false;
    };

    explicit InstrumentDisplay(const SpectrumPlot::YScale& defaultScale);

    /// Redraws from the data last supplied (called when a tick changes).
    virtual void rebuild() = 0;
    bool isShown(const Entry& entry) const { return choices_.value(entry.key, entry.shownByDefault); }
    void setEntries(const QVector<Entry>& entries);
    void closeEvent(QCloseEvent* event) override;

    static QJsonObject scaleToJson(const SpectrumPlot::YScale& scale);
    static SpectrumPlot::YScale scaleFromJson(const QJsonObject& json, const SpectrumPlot::YScale& fallback);

    SpectrumPlot::YScale defaultScale_;
    SpectrumPlot* plot_;
    QHBoxLayout* controls_;  ///< Row above the plot; the scale controls are its last items.
    QSplitter* splitter_;    ///< Plot (index 0) and side panel.
    QTabWidget* side_;       ///< Side panel: Traces, Markers, ...

private:
    QListWidget* traceList_;
    QVector<Entry> entries_;
    QMap<QString, bool> choices_;  ///< Ticks that differ from the default, by entry key.
};

}  // namespace rf
