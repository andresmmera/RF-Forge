#pragma once
/// \file SpectrumPlot.h
/// Spectrum-analyser style plot: several traces (one per scope) on a common
/// dBm-vs-MHz axis, with markers, a hover cursor and wheel zoom.
///
/// Mouse:
///   * click        place the selected marker (creates one if none exists)
///   * click+drag   on a marker grabs it; elsewhere moves the selected marker
///   * wheel        zoom the frequency axis around the pointer
///   * double-click reset zoom
///
/// Pure QPainter, no extra Qt modules required.

#include <QColor>
#include <QVector>

#include "dsp/Spectrum.h"
#include "gui/PlotCanvas.h"

namespace rf {

/// \brief Spectrum-analyzer style plot with traces, bands, markers and zoom.
class SpectrumPlot : public PlotCanvas {
    Q_OBJECT
public:
    static constexpr int kMaxMarkers = 8;

    /// Shaded frequency band (a measured channel) drawn behind a trace.
    struct Band {
        double lowHz = 0.0;
        double highHz = 0.0;
        bool main = false;  ///< Wanted channel (darker) vs adjacent channel.
        QString label;
    };
    /// \brief One curve of the plot (a scope trace or an S-parameter).
    struct Trace {
        int id = -1;  ///< Stable identity (the scope's block id); markers refer to it.
        QString label;
        Spectrum spectrum;
        QColor color;
        QVector<Band> bands;
        /// A circle with a text at a point of the plot.
        struct Callout {
            double x = 0.0, y = 0.0;
            QString text;
            int below = 0;  ///< Row of the text below the circle; 0: above it.
        };
        QVector<Callout> callouts;
        Qt::PenStyle style = Qt::SolidLine;
        bool showPoints = false;  ///< Mark every point of the line.
        bool inLegend = true;
    };
    /// A marker sits on one trace and always snaps to that trace's bins.
    struct Marker {
        int traceId = -1;
        double freqHz = 0.0;
    };
    /// What a marker currently reads from its trace.
    struct Reading {
        bool valid = false;
        double freqHz = 0.0;
        double levelDbm = 0.0;
        QColor color;
    };

    /// Vertical scale chosen by the user.
    struct YScale {
        bool automatic = true;  ///< Follow the data; `top` (and `range`, when fitting to data) are then ignored.
        double top = 0.0;       ///< Level at the top of the plot.
        double range = 100.0;   ///< Span from top to bottom.
    };

    explicit SpectrumPlot(QWidget* parent = nullptr);

    // ---- Traces ----------------------------------------------------------
    /// Replaces the traces. Markers and zoom are kept.
    void setTraces(const QVector<Trace>& traces);
    const QVector<Trace>& traces() const { return traces_; }
    /// Configures the Y axis. `unit` is "dBm" for spectra, "dB" / "deg" for
    /// S-parameters. With `fitToData` the automatic scale spans the data
    /// instead of a given range below the peak. `note` replaces the footer text.
    void setYAxis(const QString& unit, const QString& note = QString(), bool fitToData = false);
    /// \brief For a plot against something other than the frequency. The x values of the traces are then
    /// 1e6 times the value to show (as Hz for MHz).
    void setXAxis(const QString& title, const QString& unit);
    bool isFrequencyAxis() const { return xTitle_.isEmpty(); }
    QString xUnit() const { return xUnit_; }
    QString yUnit() const { return yUnit_; }
    /// Writes the marker values on the plot, for a window without a marker table.
    void setReadingsOnPlot(bool on) { readingsOnPlot_ = on; }
    /// Puts the legend in the lower right corner instead of the upper one.
    void setLegendAtBottom(bool on) { legendAtBottom_ = on; }
    /// Text shown while there are no traces.
    void setPlaceholderText(const QString& text) { placeholder_ = text; update(); }

    // ---- Scale -----------------------------------------------------------
    void setYScale(const YScale& scale);
    const YScale& yScale() const { return yScale_; }
    bool fitsYToData() const { return fitY_; }
    double yTop() const { return yMax_; }             ///< Top of the axis as drawn.
    double yRange() const { return yMax_ - yMin_; }   ///< Span of the axis as drawn.
    /// Shows a given frequency range. Ignored if it is empty or contains no data.
    void setFrequencyRange(double startHz, double stopHz);
    void showFullSpan();
    bool isZoomed() const { return zoomed_; }
    double viewStartHz() const { return viewMin_; }
    double viewStopHz() const { return viewMax_; }

    // ---- Markers ---------------------------------------------------------
    const QVector<Marker>& markers() const { return markers_; }
    void setMarkers(const QVector<Marker>& markers);  ///< Replaces all markers (at most kMaxMarkers).
    int markerCount() const { return static_cast<int>(markers_.size()); }
    int selectedMarker() const { return selected_; }
    Reading reading(int marker) const;
    /// Trace a marker reads from (the first trace if its own has vanished).
    const Trace* traceForMarker(int marker) const;

    void addMarker();  ///< New marker on the highest peak of the first trace.
    void removeMarker(int marker);
    void clearMarkers();
    void selectMarker(int marker);
    void setMarkerFrequency(int marker, double freqHz);  ///< Snaps to a bin.
    void setMarkerTrace(int marker, int traceId);
    void markerToPeak(int marker);
    void markerToMin(int marker);
    void markerToNextPeak(int marker, bool toRight);

signals:
    /// Markers, their readings or the traces they read have changed.
    void markersChanged();
    /// The visible frequency range or the vertical scale has changed.
    void scaleChanged();

protected:
    void paintPlot(QPainter& painter) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    const Trace* traceById(int id) const;
    QRect plotRect() const;
    double xToPixel(double freqHz) const;
    double yToPixel(double dbm) const;
    double pixelToFreq(double x) const;
    int markerNear(int pixelX) const;
    void updateRanges();
    void resetZoom();

    void drawAxes(QPainter& p) const;
    void drawTraces(QPainter& p) const;
    void drawLegend(QPainter& p) const;
    void drawMarkers(QPainter& p) const;
    void drawCursor(QPainter& p) const;
    void drawReadings(QPainter& p) const;  ///< Marker values, for graphs on a sheet.

    QVector<Trace> traces_;
    QVector<Marker> markers_;
    int selected_ = -1;
    bool dragging_ = false;

    YScale yScale_;
    double dataMin_ = 0.0, dataMax_ = 1.0;  ///< Frequency extent of all traces, Hz.
    double viewMin_ = 0.0, viewMax_ = 1.0;  ///< Visible frequency range, Hz.
    bool zoomed_ = false;
    double yMin_ = -100.0, yMax_ = 0.0;  ///< dBm
    QString yUnit_ = "dBm";
    QString placeholder_ = tr("Add Scope blocks, connect them to any output, then press Run (F5).");
    QString axisNote_;  ///< Footer text; empty = default (resolution bandwidth).
    bool fitY_ = false;
    bool readingsOnPlot_ = false;
    bool legendAtBottom_ = false;
    QString xTitle_, xUnit_ = "MHz";  ///< Without a title the axis is the frequency.
    int cursorX_ = -1;  ///< Hover cursor pixel column, -1 = hidden.
};

}  // namespace rf
