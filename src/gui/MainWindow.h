#pragma once
/// \file MainWindow.h
/// \brief Application window.
/// \ingroup gui
///
/// A ribbon with the block symbols sits above the schematic. A project is a set
/// of cells, shown as tabs above the schematic sheet. The instruments are
/// **display windows** (dock widgets at the bottom, tabbed by default; drag a tab
/// out to get a separate window):
///   * "Spectrum 1..6": scope traces, markers, channel power / ACLR. Every Scope
///     chooses its display in its properties;
///   * "Network 1..4": S-parameters (magnitude, phase, Smith chart); every Network
///     Analyzer chooses its display;
///   * "Cascade" (gain / noise figure budget) and "Log".
/// The last simulation type that was run (spectrum or S-parameters) is repeated
/// automatically after every change (Simulation > Auto re-run).

#include <map>
#include <vector>

#include <QMainWindow>
#include <QString>

#include "core/CascadeAnalysis.h"
#include "core/NetworkAnalysis.h"
#include "core/Project.h"
#include "core/Simulator.h"
#include "dsp/Spectrum.h"

class QAction;
class QComboBox;
class QDockWidget;
class QPlainTextEdit;
class QSpinBox;
class QTabBar;
class QTimer;

namespace rf {

class CascadePanel;
class PropertyEditor;
class Ribbon;
class SParamView;
class SchematicScene;
class SchematicView;
class SpectrumDisplay;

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
    /// A structural edit (block added/removed, wire made/removed).
    void onCircuitEdited();
    /// A block name or parameter changed; `key` says which ("name" for the name).
    void onParameterChanged(const QString& key);
    /// Rebuilds the spectrum displays and the cascade table from cached data (cheap, no FFT).
    void updatePlot();
    /// Recomputes the cached spectrum of every scope (after Run or an FFT size change).
    void recomputeSpectra();
    // Help
    void openDocumentation();
    void about();

private:
    /// Which analysis was run last in a cell; it is repeated automatically after changes.
    enum class RunKind { None, Spectrum, Network };

    /// Everything the window keeps per cell. Index-aligned with the project's cells.
    struct CellView {
        SchematicScene* scene = nullptr;
        SimulationResult result;
        std::map<int, Spectrum> spectra;  ///< Scope block id -> spectrum.
        NetworkAnalysisResult network;
        QString log;
        RunKind lastRun = RunKind::None;
        bool needsFit = true;  ///< Zoom the schematic to fit the first time it is shown.
    };

    void createLayout();
    void createActions();
    void populateExamplesMenu();

    // Display windows
    SpectrumDisplay* spectrumDisplay(const QString& name);
    SParamView* networkDisplay(const QString& name);
    void addBottomDock(QDockWidget* dock);
    void updateNetworkDisplays();
    void clearDisplayMarkers();

    // Cells
    void addCellView(Project::Cell& cell, bool select);
    void destroyCellViews();
    void rebuildCellViews(int selectIndex);
    void updateSheetNumbers();
    SchematicScene* currentScene() const;
    CellView* currentView();
    const Signal* signalInto(CellView& view, int blockId);
    void simulateCell(CellView& view);
    void computeSpectra(CellView& view);
    void doSimulation(bool interactive);
    void doNetworkAnalysis(bool interactive);
    /// Repeats the last analysis of the current cell shortly after a change (debounced).
    void scheduleRerun();

    bool loadProjectFile(const QString& path, bool isExample);
    bool saveTo(const QString& path);
    void updateTitle();

    Project project_;
    std::vector<CellView> views_;
    QString currentFile_;

    Ribbon* ribbon_ = nullptr;
    QTabBar* cellTabs_ = nullptr;
    SchematicView* view_ = nullptr;
    CascadePanel* cascadePanel_ = nullptr;
    PropertyEditor* properties_ = nullptr;
    QPlainTextEdit* logView_ = nullptr;
    QComboBox* fftSizeCombo_ = nullptr;
    QSpinBox* rangeSpin_ = nullptr;
    QMenu* examplesMenu_ = nullptr;
    QAction* autoRunAction_ = nullptr;
    QTimer* rerunTimer_ = nullptr;

    QDockWidget* bottomAnchor_ = nullptr;  ///< First bottom dock; the others are tabbed with it.
    std::map<QString, QDockWidget*> spectrumDocks_;
    std::map<QString, SpectrumDisplay*> spectrumDisplays_;
    std::map<QString, QDockWidget*> networkDocks_;
    std::map<QString, SParamView*> networkDisplays_;
};

}  // namespace rf
