#pragma once
/// \file MainWindow.h
/// \brief Application window.
/// \ingroup gui
///
/// A ribbon with the block symbols sits above the schematic. A project is a set
/// of cells, managed in the project tree on the left. System-level cells are block
/// diagrams; circuit-level cells are circuits of components that give S-parameters
/// and can be used as a block in the system-level ones. "Cascade" (gain / noise
/// figure budget) and "Log" are docked below it. The instruments are separate
/// top-level **display windows**, each with its own traces, scale and markers:
///   * "Spectrum N": scope traces, channel power / ACLR. Every Scope chooses its
///     default display in its properties;
///   * "Network N": S-parameters (magnitude, phase, Smith chart); every Network
///     Analyzer chooses its default display;
///   * "Noise N": noise figure, gain and noise temperature of the Noise Figure
///     Analyzers. They are run together with the network analyzers.
/// Running an analysis opens the displays that have something to show; the
/// Displays menu opens, closes and adds displays. Their settings belong to the
/// cell (Project::Cell::displays) and are saved with the project.
/// The last simulation type that was run (spectrum or S-parameters) is repeated
/// automatically after every change (Simulation > Auto re-run).

#include <map>
#include <memory>
#include <set>
#include <vector>

#include <QElapsedTimer>
#include <QJsonArray>
#include <QMainWindow>
#include <QString>

#include "core/CascadeAnalysis.h"
#include "core/NetworkAnalysis.h"
#include "core/EvmAnalysis.h"
#include "core/InterceptAnalysis.h"
#include "core/NoiseAnalysis.h"
#include "core/Project.h"
#include "core/Simulator.h"
#include "dsp/Spectrum.h"

class QAction;
class QComboBox;
class QDockWidget;
class QDoubleSpinBox;
class QPlainTextEdit;
class QTimer;

namespace rf {

class CascadePanel;
class ExampleBrowser;
class InstrumentDisplay;
class ProjectTree;
class PropertyEditor;
class Ribbon;
class SchematicScene;
class SweepWindow;
class SchematicView;

/// \brief Main application window (see the file description).
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow();
    ~MainWindow() override;

    /// \brief Loads a project file (or ":/examples/..." resource). Returns false on failure.
    bool openProjectFile(const QString& path);
    /// \brief Prints the sheets of all cells to a PDF, one page each (no dialogs). Simulates the
    /// cells whose graphs have no results yet. Used by "Export PDF" and by the command-line mode.
    bool exportPdfTo(const QString& path, QString* error = nullptr);
    /// \brief Whether the schematics differ from the saved project (settings of the displays do not count).
    bool hasUnsavedChanges();

protected:
    void closeEvent(QCloseEvent* event) override;
    bool eventFilter(QObject* object, QEvent* event) override;

private slots:
    // Project
    void newProject();
    void openProject();
    bool saveProject();
    bool saveProjectAs();
    void exportPdf();
    // Edit
    void undo();
    void redo();
    void copy();
    void cut();
    void paste();  ///< Copied blocks, or else the image of the clipboard.
    // Cells
    void newCell(rf::CellLevel level);
    void duplicateCell(int index);
    void renameCell(int index);
    void deleteCell(int index);
    void editSheet(int index);
    void selectCell(int index);
    void onBlockActivated(rf::Block* block);  ///< Double click: opens the cell behind a Circuit Cell block.
    // Analysis
    void runSimulation();       ///< Time-domain run of the current cell (F5).
    void runNetworkAnalysis();  ///< S-parameter and noise figure sweeps of the current cell (F6).
    /// A structural edit (block added/removed, wire made/removed).
    void onCircuitEdited();
    /// A block name or parameter changed; `key` says which ("name" for the name).
    void onParameterChanged(const QString& key);
    /// Redraws the displays and the cascade table from cached data (cheap, no FFT).
    void updateDisplays();
    /// Recomputes the cached spectrum of every scope (after Run or an FFT size change).
    void recomputeSpectra();
    // Help
    void openDocumentation(const QString& page = "index.html");
    void showSweep();     ///< Opens the window of the parameter sweep (F7).
    void showExamples();  ///< Opens the window with the example projects.
    void about();

private:
    /// Which analysis was run last in a cell; it is repeated automatically after changes.
    enum class RunKind { None, Spectrum, Network };

    /// Everything the window keeps per cell. Index-aligned with the project's cells.
    struct CellView {
        SchematicScene* scene = nullptr;
        SimulationResult result;
        std::map<int, Spectrum> spectra;  ///< Scope block id -> spectrum.
        std::map<int, ScopeEvm> evm;      ///< Scope block id -> EVM, for the scopes that measure it.
        NetworkAnalysisResult network;
        NoiseAnalysisResult noise;
        InterceptAnalysisResult intercepts;
        QString log;
        RunKind lastRun = RunKind::None;
        bool needsFit = true;  ///< Zoom the schematic to fit the first time it is shown.
        int circuitRevision = 0;  ///< Value of circuitRevision_ when the results were computed.
        std::set<QString> openDisplays;  ///< Display windows that are open while this cell is shown.
    };

    void createLayout();
    void createActions();

    // Display windows
    std::set<QString> displayNames();  ///< Displays that exist in the current cell.
    InstrumentDisplay* display(const QString& name);
    void removeDisplay(const QString& name);
    void addDisplay(const QString& prefix);  ///< New display "<prefix> N" chosen by the user.
    void showDisplay(const QString& name);
    void onDisplayClosed(const QString& name);
    void openDisplaysWithTraces(const QString& prefix);
    void storeDisplays();                    ///< Saves the settings of all displays into the shown cell.
    void updateDisplayTitles();
    std::unique_ptr<InstrumentDisplay> createDisplay(const QString& name, const Project::Cell& cell) const;
    /// Gives a display all the traces of a cell that fit its type.
    static void feedDisplay(InstrumentDisplay& window, const QString& name, const CellView& view);
    /// Draws the plot of a display for a graph on the sheet of any cell (the PDF prints them all).
    void paintGraph(const SchematicScene* scene, const QString& name, QPainter& painter, const QSize& size);
    void placeGraph(const QString& name);
    void showGraphMenu(int graphId, const QPoint& screenPos);
    void renameGraph(int graphId);
    void editText(int noteId);                 ///< Opens the markdown editor for a text block.
    void addText(const QPointF& position);     ///< The same for a new one.
    void pasteImage(const QPointF& position);  ///< Puts the image of the clipboard on the sheet.
    void showNoteMenu(int noteId, const QPoint& screenPos);
    void showSheetMenu(const QPointF& position, const QPoint& screenPos);
    QPointF viewCentre() const;                ///< Middle of the visible part of the sheet.
    bool isOnSheet(const QString& name) const;  ///< The shown cell has a graph of this display.
    void populateDisplaysMenu();

    // Cells
    void addCellView(Project::Cell& cell, bool select);
    void destroyCellViews();
    void rebuildCellViews(int selectIndex);
    void updateSheetNumbers();
    SchematicScene* currentScene() const;
    CellView* currentView();
    void refreshTree();
    void showCell(int index);
    /// True if the cell uses circuit-level cells that changed after its last run.
    bool isOutdated(const CellView& view) const;
    const Signal* signalInto(CellView& view, int blockId);
    void simulateCell(CellView& view);
    void computeSpectra(CellView& view);
    void doSimulation(bool interactive);
    void doNetworkAnalysis(bool interactive);
    /// Repeats the last analysis of the current cell shortly after a change (debounced).
    void scheduleRerun();
    /// Writes the results of the intercept point meters on their blocks.
    void showReadings(CellView& view);
    /// Forgets the results of the meters, which are no longer valid.
    void clearReadings(CellView& view);

    /// The contents that undo restores: the cells without their display settings.
    QJsonArray snapshot() const;
    /// Records the state after an edit as one undo step. Does nothing if nothing changed.
    void checkpoint();
    void resetHistory();  ///< After loading or creating a project: nothing to undo, nothing to save.
    void stepHistory(std::vector<QJsonArray>& from, std::vector<QJsonArray>& to);
    void restore(const QJsonArray& cells);
    /// Asks what to do with unsaved changes. False if the user cancels.
    bool mayDiscardChanges();

    bool loadProjectFile(const QString& path, bool isExample);
    bool saveTo(const QString& path);
    void updateTitle();

    Project project_;
    std::vector<CellView> views_;
    int currentCell_ = -1;     ///< Index of the open cell.
    int circuitRevision_ = 1;  ///< Counts the edits of circuit-level cells.
    QString currentFile_;
    QByteArray copied_;        ///< On the web only: blocks copied in this window.
    QElapsedTimer lastPaste_;  ///< On the web only.

    QJsonArray current_, saved_;            ///< Contents after the last edit, and as in the file.
    std::vector<QJsonArray> undo_, redo_;   ///< Earlier and later contents, the next one at the back.
    QTimer* checkpointTimer_ = nullptr;     ///< Joins quick edits, such as typing, into one step.

    Ribbon* ribbon_ = nullptr;
    ProjectTree* tree_ = nullptr;
    SchematicView* view_ = nullptr;
    CascadePanel* cascadePanel_ = nullptr;
    PropertyEditor* properties_ = nullptr;
    QPlainTextEdit* logView_ = nullptr;
    QDoubleSpinBox* bandwidthBox_ = nullptr;  ///< Simulated bandwidth of the open cell.
    QComboBox* fftSizeCombo_ = nullptr;
    QMenu* displaysMenu_ = nullptr;
    QMenu* viewMenu_ = nullptr;
    QAction* autoRunAction_ = nullptr;
    QAction* runSpectrumAction_ = nullptr;
    QAction* rotateAction_ = nullptr;
    QTimer* rerunTimer_ = nullptr;

    QDockWidget* logDock_ = nullptr;
    std::map<QString, InstrumentDisplay*> displays_;  ///< By name; top-level windows owned by this class.
    std::map<QString, QByteArray> displayGeometry_;   ///< Window placement, kept while a display does not exist.
    SweepWindow* sweep_ = nullptr;                    ///< Likewise.
    ExampleBrowser* examples_ = nullptr;              ///< Top-level window, created when it is first opened.
    Project::Cell* shownCell_ = nullptr;              ///< Cell whose settings the displays hold.
};

}  // namespace rf
