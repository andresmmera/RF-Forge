#pragma once
/// \file MainWindow.h
/// \brief Application window.
/// \ingroup gui
///
/// A ribbon with the block symbols sits above the schematic. A project is a set
/// of cells, shown as tabs above the schematic sheet. For the current cell the
/// bottom area has two analyzers:
///   * Spectrum analyzer: scope traces, markers, channel power / ACLR, cascade
///     budget, log;
///   * Network analyzer: S-parameters (magnitude, phase, Smith chart).

#include <map>
#include <vector>

#include <QMainWindow>

#include "core/CascadeAnalysis.h"
#include "core/NetworkAnalysis.h"
#include "core/Project.h"
#include "core/Simulator.h"
#include "dsp/Spectrum.h"

class QComboBox;
class QPlainTextEdit;
class QSpinBox;
class QTabBar;
class QTabWidget;

namespace rf {

class CascadePanel;
class SchematicView;
class ChannelPanel;
class MarkerPanel;
class PropertyEditor;
class Ribbon;
class SParamView;
class SchematicScene;
class SpectrumPlot;

/// \brief Main application window (see the file description).
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow();

    /// \brief Loads a project file (or ":/examples/..." resource). Returns false on failure.
    bool openProjectFile(const QString& path);
    /// \brief Simulates what is needed and writes the PDF report (no dialogs). Used by
    /// the "Export report" command and by the command-line mode.
    bool exportReportTo(const QString& path, QString* error = nullptr);

private slots:
    // Project
    void newProject();
    void openProject();
    bool saveProject();
    bool saveProjectAs();
    void exportPdf();
    // Cells
    void newCell();
    void duplicateCell();
    void renameCell();
    void deleteCell();
    void editSheet();
    void onCellSelected(int index);
    // Analysis
    void runSimulation();       ///< Time-domain run of the current cell (F5).
    void runNetworkAnalysis();  ///< S-parameter sweep of the current cell (F6).
    void onCircuitEdited();
    /// Rebuilds the spectrum traces, measurements and budgets from cached data (cheap, no FFT).
    void updatePlot();
    /// Recomputes the cached spectrum of every scope (after Run or an FFT size change).
    void recomputeSpectra();
    // Help
    void openDocumentation();
    void about();

private:
    /// Everything the window keeps per cell. Index-aligned with the project's cells.
    struct CellView {
        SchematicScene* scene = nullptr;
        SimulationResult result;
        std::map<int, Spectrum> spectra;  ///< Scope block id -> spectrum.
        NetworkAnalysisResult network;
        QString log;
        bool needsFit = true;  ///< Zoom the schematic to fit the first time it is shown.
    };

    void createLayout();
    void createActions();
    void populateExamplesMenu();

    void addCellView(Project::Cell& cell, bool select);
    void destroyCellViews();
    void rebuildCellViews(int selectIndex);
    void updateSheetNumbers();
    SchematicScene* currentScene() const;
    CellView* currentView();
    const Signal* signalInto(CellView& view, int blockId);
    void simulateCell(CellView& view);
    void computeSpectra(CellView& view);

    bool loadProjectFile(const QString& path, bool isExample);
    bool saveTo(const QString& path);
    void updateTitle();

    Project project_;
    std::vector<CellView> views_;
    QString currentFile_;

    Ribbon* ribbon_;
    QTabBar* cellTabs_;
    SchematicView* view_;
    QTabWidget* analyzerTabs_;
    SpectrumPlot* plot_;
    MarkerPanel* markerPanel_;
    ChannelPanel* channelPanel_;
    CascadePanel* cascadePanel_;
    SParamView* sparamView_;
    PropertyEditor* properties_;
    QPlainTextEdit* logView_;
    QComboBox* fftSizeCombo_;
    QSpinBox* rangeSpin_;
    QMenu* examplesMenu_ = nullptr;
};

}  // namespace rf
