#include "gui/MainWindow.h"

#include <algorithm>

#include <QAction>
#include <QApplication>
#include <QBuffer>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QCoreApplication>
#include <QCursor>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QInputDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QPlainTextEdit>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSet>
#include <QStatusBar>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

#include "blocks/CellBlock.h"
#include "blocks/InterceptMeterBlock.h"
#include "blocks/ScopeBlock.h"
#include "dsp/ChannelMeasurement.h"
#include "gui/BlockItem.h"
#include "gui/CascadePanel.h"
#include "gui/ExampleBrowser.h"
#include "gui/InstrumentDisplay.h"
#include "gui/InterceptView.h"
#include "gui/MarkdownDialog.h"
#include "gui/ProjectTree.h"
#include "gui/Platform.h"
#include "gui/PropertyEditor.h"
#include "gui/Ribbon.h"
#include "gui/NoiseView.h"
#include "gui/SParamView.h"
#include "gui/SchematicScene.h"
#include "gui/SchematicView.h"
#include "gui/SheetDialog.h"
#include "gui/SpectrumDisplay.h"
#include "gui/SpectrumPlot.h"
#include "gui/SweepWindow.h"

namespace rf {
namespace {

/// Each scope keeps the same colour for its whole life (chosen by block id).
QColor traceColor(int blockId) {
    static const QList<QColor> colors = {"#1f77b4", "#d62728", "#2ca02c", "#ff7f0e",
                                         "#9467bd", "#8c564b", "#e377c2", "#17becf"};
    return colors[blockId % colors.size()];
}

const char* const kSpectrum = "Spectrum";  ///< First word of every display name: selects its type.
const char* const kNetwork = "Network";
const char* const kNoise = "Noise";
const char* const kIntercept = "Intercept";

const char* const kBlocksMimeType = "application/x-rf-forge-blocks";
const char* const kOpenFilter = "RF project (*.rfproj *.rfsim)";
const char* const kSaveFilter = "RF project (*.rfproj)";
const char* const kStartupExample = ":/examples/01_lte_transmitter_linearity.rfproj";

/// True if the user ticked a trace that the display would not show by itself.
bool hasOwnTraces(const QJsonObject& displayState) {
    const QJsonObject ticks = displayState["traces"].toObject();
    return std::any_of(ticks.begin(), ticks.end(), [](const QJsonValue& shown) { return shown.toBool(); });
}

}  // namespace

MainWindow::MainWindow() {
    resize(1560, 980);
    createLayout();
    createActions();

    connect(properties_, &PropertyEditor::parameterChanged, this, &MainWindow::onParameterChanged);
    if (!loadProjectFile(kStartupExample, true)) newProject();
    updateTitle();
    qApp->installEventFilter(this);
}

MainWindow::~MainWindow() {
    for (CellView& v : views_) {  // first: a scene reports its selection to widgets that are deleted later
        v.scene->disconnect();
        delete v.scene;
    }
    for (auto& [name, window] : displays_) delete window;  // top-level windows: no parent deletes them
    delete examples_;
    delete sweep_;
}

// ---- UI construction --------------------------------------------------------

void MainWindow::createLayout() {
    // Ribbon + schematic sheet.
    ribbon_ = new Ribbon;
    connect(ribbon_, &Ribbon::blockRequested, this, [this](const QString& typeName) {
        if (SchematicScene* scene = currentScene()) {
            scene->addBlock(typeName, viewCentre());
        }
    });

    connect(ribbon_, &Ribbon::graphRequested, this, [this](const QString& type) {
        // The first display with something to show that is not on the sheet yet, or simply the first one.
        QString name = type + " 1";
        for (const auto& [candidate, window] : displays_) {
            if (candidate.startsWith(type) && window->hasTraces() && !isOnSheet(candidate)) { name = candidate; break; }
        }
        placeGraph(name);
    });

    connect(ribbon_, &Ribbon::textRequested, this, [this] { addText(viewCentre()); });
    connect(ribbon_, &Ribbon::imageRequested, this, [this] { pasteImage(viewCentre()); });

    view_ = new SchematicView;

    auto* schematic = new QWidget;
    auto* schematicLayout = new QVBoxLayout(schematic);
    schematicLayout->setContentsMargins(0, 0, 0, 0);
    schematicLayout->setSpacing(2);
    schematicLayout->addWidget(ribbon_);
    schematicLayout->addWidget(view_, 1);

    setCentralWidget(schematic);

    // Left: project tree.
    tree_ = new ProjectTree;
    auto* treeDock = new QDockWidget(tr("Project"), this);
    treeDock->setObjectName("dock_Project");
    treeDock->setWidget(tree_);
    addDockWidget(Qt::LeftDockWidgetArea, treeDock);
    resizeDocks({treeDock}, {270}, Qt::Horizontal);
    connect(tree_, &ProjectTree::cellRequested, this, &MainWindow::selectCell);
    connect(tree_, &ProjectTree::blockRequested, this, [this](int cell, int blockId) {
        selectCell(cell);
        if (SchematicScene* scene = currentScene()) scene->selectBlock(blockId);
    });
    connect(tree_, &ProjectTree::newCellRequested, this, &MainWindow::newCell);
    connect(tree_, &ProjectTree::renameRequested, this, &MainWindow::renameCell);
    connect(tree_, &ProjectTree::duplicateRequested, this, &MainWindow::duplicateCell);
    connect(tree_, &ProjectTree::deleteRequested, this, &MainWindow::deleteCell);
    connect(tree_, &ProjectTree::sheetRequested, this, &MainWindow::editSheet);
    connect(tree_, &ProjectTree::placeRequested, this, [this](int cell) {
        SchematicScene* scene = currentScene();
        if (!scene || scene->circuit().level() != CellLevel::System) return;
        Block* block = scene->addBlock(CellBlock::kTypeName, viewCentre());
        block->setName(project_.cell(cell).name);
        block->setParameter("cell", project_.cell(cell).name);
        scene->refreshBlocks();
        scene->selectBlock(block->id());
        refreshTree();
    });

    // Cascade and Log share one low dock area; the instruments are separate windows.
    cascadePanel_ = new CascadePanel;
    logView_ = new QPlainTextEdit;
    logView_->setReadOnly(true);
    logView_->setMaximumBlockCount(500);
    auto addDock = [this](const QString& title, QWidget* widget) {
        auto* dock = new QDockWidget(title, this);
        dock->setObjectName("dock_" + title);
        dock->setWidget(widget);
        addDockWidget(Qt::BottomDockWidgetArea, dock);
        return dock;
    };
    QDockWidget* cascadeDock = addDock("Cascade", cascadePanel_);
    logDock_ = addDock("Log", logView_);
    tabifyDockWidget(cascadeDock, logDock_);
    cascadeDock->raise();
    resizeDocks({cascadeDock}, {170}, Qt::Vertical);

    // Right: property editor.
    properties_ = new PropertyEditor;
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setWidget(properties_);
    auto* propertiesDock = new QDockWidget(tr("Properties"), this);
    propertiesDock->setObjectName("dock_Properties");
    propertiesDock->setWidget(scroll);
    propertiesDock->setMinimumWidth(290);
    addDockWidget(Qt::RightDockWidgetArea, propertiesDock);
    resizeDocks({propertiesDock}, {330}, Qt::Horizontal);
}

void MainWindow::createActions() {
    auto* file = menuBar()->addMenu(tr("&File"));
    auto* edit = menuBar()->addMenu(tr("&Edit"));
    viewMenu_ = menuBar()->addMenu(tr("&View"));
    auto* sim = menuBar()->addMenu(tr("&Simulation"));
    displaysMenu_ = menuBar()->addMenu(tr("&Displays"));
    connect(displaysMenu_, &QMenu::aboutToShow, this, &MainWindow::populateDisplaysMenu);
    auto* help = menuBar()->addMenu(tr("&Help"));
    auto* toolbar = addToolBar(tr("Main"));
    toolbar->setMovable(false);

    auto addAction = [&](QMenu* menu, const QString& text, const QKeySequence& key, auto slot, bool onToolbar) {
        QAction* a = menu->addAction(text, this, slot);
        a->setShortcut(key);
        if (onToolbar) toolbar->addAction(a);
        return a;
    };
    addAction(file, tr("&New project"), QKeySequence::New, &MainWindow::newProject, true)->setIconText(tr("New"));
    addAction(file, tr("&Open project…"), QKeySequence::Open, &MainWindow::openProject, true)->setIconText(tr("Open"));
    addAction(file, tr("&Save project"), QKeySequence::Save, &MainWindow::saveProject, true)->setIconText(tr("Save"));
    file->addAction(tr("Save project &as…"), this, &MainWindow::saveProjectAs);
    file->addSeparator();
    addAction(file, tr("Export &PDF…"), QKeySequence(Qt::CTRL | Qt::Key_P), &MainWindow::exportPdf, true);
    if (!platform::kIsWeb) file->addSeparator();
    if (!platform::kIsWeb) file->addAction(tr("&Quit"), QKeySequence::Quit, this, &QWidget::close);

    // Shortcuts of the project tree's commands for the open cell.
    auto cellShortcut = [this](const QString& text, const QKeySequence& key, void (MainWindow::*slot)(int)) {
        auto* action = new QAction(text, this);
        action->setShortcut(key);
        connect(action, &QAction::triggered, this, [this, slot] { (this->*slot)(currentCell_); });
        QMainWindow::addAction(action);
    };
    cellShortcut(tr("Rename cell"), Qt::Key_F2, &MainWindow::renameCell);
    cellShortcut(tr("Sheet properties"), Qt::Key_F4, &MainWindow::editSheet);

    viewMenu_->addAction(tr("Zoom to &content"), QKeySequence(Qt::CTRL | Qt::Key_9), this, [this] {
        if (SchematicScene* s = currentScene()) view_->fitArea(s->itemsBoundingRect().adjusted(-60, -60, 60, 60));
    });
    viewMenu_->addAction(tr("Zoom to fit &sheet"), QKeySequence(Qt::CTRL | Qt::Key_0), this, [this] {
        if (SchematicScene* s = currentScene()) view_->fitArea(s->sheetRect().adjusted(-20, -20, 20, 20));
    });
    viewMenu_->addAction(tr("Zoom &in"), QKeySequence::ZoomIn, this, [this] { view_->zoomBy(1.25); });
    viewMenu_->addAction(tr("Zoom &out"), QKeySequence::ZoomOut, this, [this] { view_->zoomBy(0.8); });

    viewMenu_->addSeparator();  // panels of the main window can be hidden to leave more room for the schematic
    for (QDockWidget* dock : findChildren<QDockWidget*>()) viewMenu_->addAction(dock->toggleViewAction());

    toolbar->addSeparator();
    runSpectrumAction_ = addAction(sim, tr("&Run spectrum (time domain)"), Qt::Key_F5, &MainWindow::runSimulation, true);
    runSpectrumAction_->setToolTip(tr("Run the time-domain simulation of this cell (F5)"));
    QAction* runNetwork = addAction(sim, tr("Run &network analysis (S-parameters, noise figure, intercept points)"), Qt::Key_F6, &MainWindow::runNetworkAnalysis, true);
    runNetwork->setToolTip(tr("Sweep S-parameters of this cell (F6): of its circuit, or for its Network Analyzer blocks; and the noise figure and the intercept points for its Noise Figure Analyzers and Intercept Point Meters"));
    for (QAction* run : {runSpectrumAction_, runNetwork}) run->setShortcutContext(Qt::ApplicationShortcut);  // also from a display
    QAction* sweep = addAction(sim, tr("&Parameter sweep…"), Qt::Key_F7, &MainWindow::showSweep, false);
    sweep->setToolTip(tr("Plot a result against one parameter of a block (F7)"));
    sweep->setShortcutContext(Qt::ApplicationShortcut);
    autoRunAction_ = sim->addAction(tr("&Auto re-run after changes"));
    runSpectrumAction_->setIconText(tr("Run spectrum"));  // short texts: the toolbar must fit in the window
    runNetwork->setIconText(tr("Run network analysis"));
    autoRunAction_->setIconText(tr("Auto re-run"));
    autoRunAction_->setCheckable(true);
    autoRunAction_->setChecked(true);
    autoRunAction_->setToolTip(tr("Repeat the last analysis (spectrum or S-parameters) whenever something changes"));
    toolbar->addAction(autoRunAction_);
    auto* displaysButton = new QToolButton;
    displaysButton->setText(tr("Displays"));
    displaysButton->setToolTip(tr("Open, close or add spectrum, network, noise and intercept displays"));
    displaysButton->setMenu(displaysMenu_);
    displaysButton->setPopupMode(QToolButton::InstantPopup);
    toolbar->addWidget(displaysButton);
    rerunTimer_ = new QTimer(this);
    rerunTimer_->setSingleShot(true);
    rerunTimer_->setInterval(300);  // debounce: wait until the user stops editing
    connect(rerunTimer_, &QTimer::timeout, this, [this] {
        if (CellView* v = currentView()) {
            if (v->lastRun == RunKind::Spectrum) doSimulation(false);
            else if (v->lastRun == RunKind::Network) doNetworkAnalysis(false);
        }
    });

    addAction(help, tr("&Documentation (HTML)"), QKeySequence::HelpContents, [this] { openDocumentation(); }, false);
    QAction* examples = addAction(help, tr("&Examples"), QKeySequence(Qt::CTRL | Qt::Key_E), &MainWindow::showExamples, false);
    examples->setToolTip(tr("Browse the example projects, read what they show and open them (Ctrl+E)"));
    toolbar->insertAction(runSpectrumAction_, examples);
    toolbar->insertSeparator(runSpectrumAction_);
    help->addAction(tr("&About"), this, &MainWindow::about);

    checkpointTimer_ = new QTimer(this);
    checkpointTimer_->setSingleShot(true);
    checkpointTimer_->setInterval(400);
    connect(checkpointTimer_, &QTimer::timeout, this, [this] {
        if (QGuiApplication::mouseButtons() == Qt::NoButton) checkpoint();  // else the release starts the timer again
    });

    // These act only while the schematic has focus, so they never steal the keys of
    // a text field in the property editor.
    auto editAction = [&](const QString& text, const QList<QKeySequence>& keys, auto slot) {
        auto* a = new QAction(text, this);
        a->setShortcuts(keys);
        a->setShortcutContext(Qt::WidgetShortcut);
        connect(a, &QAction::triggered, this, slot);
        view_->addAction(a);
        edit->addAction(a);
        return a;
    };
    QAction* undoAction = editAction(tr("&Undo"), QKeySequence::keyBindings(QKeySequence::Undo), &MainWindow::undo);
    editAction(tr("&Redo"), QKeySequence::keyBindings(QKeySequence::Redo) << QKeySequence(Qt::CTRL | Qt::Key_Y), &MainWindow::redo);
    edit->addSeparator();
    editAction(tr("Cu&t"), QKeySequence::keyBindings(QKeySequence::Cut), &MainWindow::cut);
    editAction(tr("&Copy"), QKeySequence::keyBindings(QKeySequence::Copy), &MainWindow::copy);
    editAction(tr("&Paste"), QKeySequence::keyBindings(QKeySequence::Paste), &MainWindow::paste);
    QAction* del = editAction(tr("Delete"), {QKeySequence::Delete, QKeySequence(Qt::Key_Backspace)}, [this] {
        if (SchematicScene* scene = currentScene()) scene->deleteSelection();
    });
    edit->addSeparator();
    editAction(tr("Select &all"), QKeySequence::keyBindings(QKeySequence::SelectAll), [this] {
        if (SchematicScene* scene = currentScene()) scene->selectAll();
    });
    toolbar->addAction(undoAction);
    toolbar->addAction(del);

    rotateAction_ = new QAction(tr("Rotate"), this);
    rotateAction_->setShortcut(Qt::Key_R);
    rotateAction_->setShortcutContext(Qt::WidgetShortcut);
    rotateAction_->setToolTip(tr("Rotate the selected components (R)"));
    connect(rotateAction_, &QAction::triggered, this, [this] {
        if (SchematicScene* scene = currentScene()) scene->rotateSelection();
    });
    view_->addAction(rotateAction_);
    toolbar->addAction(rotateAction_);

    // Analyzer settings (apply to every scope).
    toolbar->addSeparator();
    toolbar->addWidget(new QLabel(tr(" Bandwidth ")));
    bandwidthBox_ = new QDoubleSpinBox;
    bandwidthBox_->setObjectName("simulatedBandwidth");
    bandwidthBox_->setRange(0.0, 100000.0);
    bandwidthBox_->setDecimals(1);
    bandwidthBox_->setSuffix(tr(" MHz"));
    bandwidthBox_->setSpecialValueText(tr("Automatic"));
    bandwidthBox_->setKeyboardTracking(false);
    bandwidthBox_->setStepType(QAbstractSpinBox::AdaptiveDecimalStepType);
    bandwidthBox_->setToolTip(tr("Simulated bandwidth of this schematic. Automatic: each source has a window just wide enough for its signal.\n"
                                 "With a value, the sources share a window of that width, and it is filled with thermal noise."));
    toolbar->addWidget(bandwidthBox_);
    connect(bandwidthBox_, &QDoubleSpinBox::valueChanged, this, [this](double mhz) {
        if (!shownCell_) return;
        shownCell_->circuit.setSimulatedBandwidthHz(mhz * 1e6);
        scheduleRerun();
    });
    toolbar->addWidget(new QLabel(tr(" FFT size ")));
    fftSizeCombo_ = new QComboBox;
    for (int n = 1024; n <= 262144; n *= 2) fftSizeCombo_->addItem(QString::number(n), n);
    fftSizeCombo_->setCurrentText("8192");
    toolbar->addWidget(fftSizeCombo_);
    connect(fftSizeCombo_, &QComboBox::currentIndexChanged, this, [this] {
        recomputeSpectra();
        updateDisplays();
    });
}

// ---- Cells ------------------------------------------------------------------------

SchematicScene* MainWindow::currentScene() const {
    const int i = currentCell_;
    return (i >= 0 && i < static_cast<int>(views_.size())) ? views_[static_cast<std::size_t>(i)].scene : nullptr;
}

MainWindow::CellView* MainWindow::currentView() {
    const int i = currentCell_;
    return (i >= 0 && i < static_cast<int>(views_.size())) ? &views_[static_cast<std::size_t>(i)] : nullptr;
}

void MainWindow::addCellView(Project::Cell& cell, bool select) {
    auto* scene = new SchematicScene(cell, this);
    scene->setGraphPainter([this, scene](const QString& name, QPainter& painter, const QSize& size) { paintGraph(scene, name, painter, size); });
    scene->rebuild();
    // Scenes outside the visible cell cannot be edited, but guard anyway.
    connect(scene, &SchematicScene::blockSelected, this, [this, scene](Block* block) {
        if (scene == currentScene()) properties_->setBlock(block);
    });
    connect(scene, &SchematicScene::circuitEdited, this, [this, scene] {
        if (scene == currentScene()) onCircuitEdited();
    });
    connect(scene, &SchematicScene::titleBlockActivated, this, [this, scene] {
        if (scene == currentScene()) editSheet(currentCell_);
    });
    connect(scene, &SchematicScene::blockActivated, this, &MainWindow::onBlockActivated);
    connect(scene, &SchematicScene::graphsEdited, this, [this, scene] {
        if (scene == currentScene()) updateDisplays();  // a graph can need a display that did not exist
    });
    connect(scene, &SchematicScene::graphActivated, this, &MainWindow::showDisplay);
    connect(scene, &SchematicScene::graphMenuRequested, this, &MainWindow::showGraphMenu);
    connect(scene, &SchematicScene::graphRenameRequested, this, &MainWindow::renameGraph);
    connect(scene, &SchematicScene::textActivated, this, &MainWindow::editText);
    connect(scene, &SchematicScene::noteMenuRequested, this, &MainWindow::showNoteMenu);
    connect(scene, &SchematicScene::sheetMenuRequested, this, &MainWindow::showSheetMenu);
    CellView view;
    view.scene = scene;
    views_.push_back(std::move(view));
    updateSheetNumbers();
    if (select) {
        refreshTree();
        selectCell(static_cast<int>(views_.size()) - 1);
    }
}

void MainWindow::updateSheetNumbers() {
    for (std::size_t i = 0; i < views_.size(); ++i) {
        views_[i].scene->setSheetNumber(static_cast<int>(i) + 1, static_cast<int>(views_.size()));
    }
}

void MainWindow::destroyCellViews() {
    properties_->setBlock(nullptr);
    view_->setScene(nullptr);
    shownCell_ = nullptr;
    if (sweep_) sweep_->setCell(nullptr);
    while (!displays_.empty()) removeDisplay(displays_.begin()->first);
    cascadePanel_->setResults({});
    for (CellView& v : views_) {
        v.scene->disconnect();
        delete v.scene;
    }
    views_.clear();
    currentCell_ = -1;
}

/// Creates scenes for every project cell (used after loading).
void MainWindow::rebuildCellViews(int selectIndex) {
    destroyCellViews();
    for (int i = 0; i < project_.cellCount(); ++i) addCellView(project_.cell(i), false);
    refreshTree();
    selectCell(selectIndex);
}

void MainWindow::refreshTree() {
    tree_->setProject(project_, currentCell_);
    if (sweep_) sweep_->setCell(shownCell_);  // blocks may have come, gone or changed their names
}

void MainWindow::selectCell(int index) {
    if (index == currentCell_) return;
    currentCell_ = index;
    showCell(index);
    tree_->setCurrentCell(index);
}

void MainWindow::onBlockActivated(Block* block) {
    if (block->kind() != Block::Kind::Cell) return;
    for (int i = 0; i < project_.cellCount(); ++i) {
        if (project_.cell(i).name == block->text("cell") && project_.cell(i).circuit.level() == CellLevel::Circuit) {
            // Later: the scene that sent the double click is about to leave the view.
            QTimer::singleShot(0, this, [this, i] { selectCell(i); });
            return;
        }
    }
}

bool MainWindow::isOutdated(const CellView& v) const {
    const auto& blocks = v.scene->circuit().blocks();
    return v.circuitRevision != circuitRevision_ &&
           std::any_of(blocks.begin(), blocks.end(), [](const auto& b) { return b->kind() == Block::Kind::Cell; });
}

void MainWindow::showCell(int index) {
    properties_->setBlock(nullptr);
    storeDisplays();  // of the cell shown until now
    shownCell_ = nullptr;
    if (sweep_) sweep_->setCell(nullptr);
    if (index < 0 || index >= static_cast<int>(views_.size())) {
        view_->setScene(nullptr);
        return;
    }
    CellView& v = views_[static_cast<std::size_t>(index)];
    view_->setScene(v.scene);
    v.scene->refreshBlocks();  // circuit-level cells used here may have changed their ports or values
    const CellLevel level = v.scene->circuit().level();
    ribbon_->setLevel(level);
    runSpectrumAction_->setEnabled(level == CellLevel::System);  // a circuit has S-parameters only
    rotateAction_->setEnabled(level == CellLevel::Circuit);
    bandwidthBox_->setEnabled(level == CellLevel::System);
    {
        const QSignalBlocker blocker(bandwidthBox_);
        bandwidthBox_->setValue(v.scene->circuit().simulatedBandwidthHz() / 1e6);
    }
    logView_->setPlainText(v.log);
    shownCell_ = &project_.cell(index);
    if (sweep_) sweep_->setCell(shownCell_);
    for (auto& [name, window] : displays_) window->setState(shownCell_->displays.value(name).toObject());
    updateDisplays();
    updateDisplayTitles();
    const std::set<QString> open = v.openDisplays;
    for (auto& [name, window] : displays_) {
        if (!open.count(name)) window->hide();
    }
    for (const QString& name : open) {
        if (displays_.count(name)) showDisplay(name);
    }

    if (v.lastRun != RunKind::None && isOutdated(v)) scheduleRerun();

    if (v.needsFit) {  // deferred: the view must have its final size first
        v.needsFit = false;
        QTimer::singleShot(0, this, [this, scene = v.scene] {
            if (scene != currentScene()) return;
            const QRectF content = scene->itemsBoundingRect();
            view_->fitArea(content.isEmpty() ? scene->sheetRect() : content.adjusted(-60, -60, 60, 60));
        });
    }
}

void MainWindow::newCell(CellLevel level) {
    addCellView(level == CellLevel::Circuit ? project_.addCircuitCell() : project_.addCell(), true);
}

void MainWindow::duplicateCell(int i) {
    if (i < 0) return;
    storeDisplays();  // the copy gets the same display settings
    addCellView(project_.duplicateCell(i), true);
}

void MainWindow::renameCell(int i) {
    if (i < 0) return;
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Rename cell"), tr("Cell name:"), QLineEdit::Normal,
                                               project_.cell(i).name, &ok).trimmed();
    if (!ok) return;
    if (!project_.renameCell(i, name)) {
        QMessageBox::warning(this, tr("Rename cell"), tr("The name is empty or already used by another cell."));
        return;
    }
    refreshTree();
    updateDisplayTitles();
    properties_->setBlock(properties_->block());  // it may show the old name of a circuit-level cell
    for (CellView& v : views_) v.scene->update();  // title blocks and Circuit Cell blocks show the name
}

void MainWindow::editSheet(int i) {
    if (i < 0) return;
    SheetDialog dialog(project_.cell(i).sheet, this);
    if (dialog.exec() != QDialog::Accepted) return;
    project_.cell(i).sheet = dialog.result();
    SchematicScene* scene = views_[static_cast<std::size_t>(i)].scene;
    scene->sheetChanged();
    if (scene == currentScene()) view_->fitArea(scene->sheetRect().adjusted(-20, -20, 20, 20));
}

void MainWindow::deleteCell(int i) {
    if (i < 0) return;
    if (project_.cellCount() <= 1) {
        QMessageBox::information(this, tr("Delete cell"), tr("A project needs at least one cell."));
        return;
    }
    QString question = tr("Delete cell \"%1\" and its schematic?").arg(project_.cell(i).name);
    const QStringList users = project_.usersOfCell(i);
    if (!users.isEmpty()) question += "\n\n" + tr("These blocks use it and will stop working:") + "\n" + users.join('\n');
    if (QMessageBox::question(this, tr("Delete cell"), question) != QMessageBox::Yes) return;

    storeDisplays();
    int next = currentCell_ > i ? currentCell_ - 1 : currentCell_;  // the open cell, or the one after the deleted one
    properties_->setBlock(nullptr);
    view_->setScene(nullptr);
    shownCell_ = nullptr;
    if (sweep_) sweep_->setCell(nullptr);
    currentCell_ = -1;
    if (project_.cell(i).circuit.level() == CellLevel::Circuit) ++circuitRevision_;
    CellView& v = views_[static_cast<std::size_t>(i)];
    v.scene->disconnect();
    delete v.scene;                     // scene before circuit: its items point into the circuit
    project_.removeCell(i);
    views_.erase(views_.begin() + i);
    updateSheetNumbers();
    refreshTree();
    selectCell(std::min(next, project_.cellCount() - 1));
}

// ---- Simulation and plotting ------------------------------------------------

const Signal* MainWindow::signalInto(CellView& view, int blockId) {
    for (const Connection& c : view.scene->circuit().connections()) {
        if (c.toBlock != blockId) continue;
        const auto it = view.result.connectionSignals.find(c.id);
        return it == view.result.connectionSignals.end() ? nullptr : &it->second;
    }
    return nullptr;
}

void MainWindow::computeSpectra(CellView& v) {
    v.spectra.clear();
    const auto fftSize = static_cast<std::size_t>(fftSizeCombo_->currentData().toInt());
    for (const auto& block : v.scene->circuit().blocks()) {
        if (block->kind() != Block::Kind::Scope) continue;
        if (const Signal* signal = signalInto(v, block->id())) v.spectra[block->id()] = computeSpectrum(*signal, fftSize);
    }
}

void MainWindow::simulateCell(CellView& v) {
    v.result = rf::runSimulation(v.scene->circuit());
    v.circuitRevision = circuitRevision_;
    computeSpectra(v);
    v.evm.clear();
    for (const auto& block : v.scene->circuit().blocks()) {
        const auto* scope = dynamic_cast<const ScopeBlock*>(block.get());
        const Signal* signal = scope && scope->measuresEvm() ? signalInto(v, scope->id()) : nullptr;
        if (!signal) continue;
        v.evm[scope->id()] = measureScopeEvm(v.scene->circuit(), scope->id(), *signal);
        v.result.log << scope->name() + ": " + v.evm[scope->id()].message;
    }
    v.log = v.result.log.join('\n');
}

void MainWindow::runSimulation() { doSimulation(true); }
void MainWindow::runNetworkAnalysis() { doNetworkAnalysis(true); }

/// Time-domain run of the current cell. `interactive` (user pressed Run) also opens the spectrum
/// displays that have traces; the automatic re-run leaves the window arrangement alone.
void MainWindow::doSimulation(bool interactive) {
    CellView* v = currentView();
    if (!v || v->scene->circuit().level() != CellLevel::System || v->scene->circuit().blocks().empty()) return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    simulateCell(*v);
    QApplication::restoreOverrideCursor();
    v->lastRun = RunKind::Spectrum;  // this is what is repeated after the next change

    logView_->setPlainText(v->log);
    updateDisplays();
    if (interactive) openDisplaysWithTraces(kSpectrum);
    statusBar()->showMessage(interactive ? tr("Simulation finished") : tr("Spectrum updated automatically"), 4000);
}

void MainWindow::doNetworkAnalysis(bool interactive) {
    CellView* v = currentView();
    if (!v) return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    v->network = rf::runNetworkAnalysis(v->scene->circuit());
    v->noise = rf::runNoiseAnalysis(v->scene->circuit());
    v->intercepts = rf::runInterceptAnalysis(v->scene->circuit());
    showReadings(*v);
    v->circuitRevision = circuitRevision_;
    QApplication::restoreOverrideCursor();
    v->lastRun = RunKind::Network;

    v->log += (v->log.isEmpty() ? "" : "\n") + QString("--- network analysis ---\n") + (v->network.log + v->noise.log + v->intercepts.log).join('\n');
    logView_->setPlainText(v->log);
    updateDisplays();
    const bool done = !v->network.sweeps.empty() || !v->noise.sweeps.empty() || !v->intercepts.results.empty();
    if (interactive) {
        if (!done) {  // the log says why
            logDock_->show();
            logDock_->raise();
        }
        if (!v->intercepts.results.empty()) openDisplaysWithTraces(kIntercept);
        if (!v->noise.sweeps.empty()) openDisplaysWithTraces(kNoise);
        if (!v->network.sweeps.empty()) openDisplaysWithTraces(kNetwork);
    }
    statusBar()->showMessage(!done ? tr("No result: see the Log window")
                                   : (interactive ? tr("Network analysis finished") : tr("Network analysis updated automatically")), 4000);
}

void MainWindow::showReadings(CellView& v) {
    const std::vector<InterceptResult>& results = v.intercepts.results;
    bool changed = false;
    for (const auto& block : v.scene->circuit().blocks()) {
        auto* meter = dynamic_cast<InterceptMeterBlock*>(block.get());
        if (!meter) continue;
        const auto it = std::find_if(results.begin(), results.end(), [&](const InterceptResult& r) { return r.meterId == meter->id(); });
        const QString reading = it != results.end() ? it->reading() : QString();
        changed = changed || reading != meter->reading();
        meter->setReading(reading);
    }
    if (changed) v.scene->refreshBlocks();
}

void MainWindow::clearReadings(CellView& v) {
    if (v.intercepts.results.empty()) return;
    v.intercepts = {};
    showReadings(v);
    updateDisplays();
}

void MainWindow::recomputeSpectra() {
    if (CellView* v = currentView()) {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        computeSpectra(*v);
        QApplication::restoreOverrideCursor();
    }
}

// ---- Display windows -----------------------------------------------------------------------

/// The displays of a cell: "Spectrum 1" and "Network 1", those selected by a scope or analyzer, those
/// the user added and those in which the user ticked extra traces.
std::set<QString> MainWindow::displayNames() {
    std::set<QString> names = {QString(kSpectrum) + " 1", QString(kNetwork) + " 1"};
    CellView* v = currentView();
    if (!v || !shownCell_) return names;
    if (v->scene->circuit().level() == CellLevel::Circuit) names.erase(QString(kSpectrum) + " 1");
    for (const auto& block : v->scene->circuit().blocks()) {
        if (const auto* scope = dynamic_cast<const ScopeBlock*>(block.get())) names.insert(scope->displayName());
        else if (block->isTwoPortInstrument() && block->hasParameter("display")) names.insert(block->text("display"));
    }
    for (auto it = shownCell_->displays.constBegin(); it != shownCell_->displays.constEnd(); ++it) {
        const QJsonObject state = it.value().toObject();
        const bool known = it.key().startsWith(kSpectrum) || it.key().startsWith(kNetwork) || it.key().startsWith(kNoise) || it.key().startsWith(kIntercept);
        const bool live = displays_.count(it.key());  // then the window knows better than the stored state
        if (known && (state["added"].toBool() || (!live && hasOwnTraces(state)))) names.insert(it.key());
    }
    for (const auto& [name, window] : displays_) {
        if (hasOwnTraces(window->state())) names.insert(name);
    }
    for (const auto& [id, graph] : shownCell_->graphs) names.insert(graph.display);
    return names;
}

std::unique_ptr<InstrumentDisplay> MainWindow::createDisplay(const QString& name, const Project::Cell& cell) const {
    std::unique_ptr<InstrumentDisplay> window;
    if (name.startsWith(kNetwork)) window = std::make_unique<SParamView>();
    else if (name.startsWith(kNoise)) window = std::make_unique<NoiseView>();
    else if (name.startsWith(kIntercept)) window = std::make_unique<InterceptView>();
    else window = std::make_unique<SpectrumDisplay>(project_.settings.value("rangeDb").toDouble(100));
    window->setObjectName(name);
    window->setState(cell.displays.value(name).toObject());
    return window;
}

bool MainWindow::isOnSheet(const QString& name) const {
    return shownCell_ && std::any_of(shownCell_->graphs.begin(), shownCell_->graphs.end(), [&](const auto& g) { return g.second.display == name; });
}

void MainWindow::placeGraph(const QString& name) {
    if (SchematicScene* scene = currentScene()) scene->addGraph(name, viewCentre());
}

void MainWindow::renameGraph(int graphId) {
    const Project::Graph& graph = shownCell_->graphs.at(graphId);
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Rename graph"), tr("Name (empty: %1):").arg(graph.display), QLineEdit::Normal, graph.title(), &ok).trimmed();
    if (ok) currentScene()->setGraphName(graphId, name == graph.display ? QString() : name);
}

void MainWindow::showGraphMenu(int graphId, const QPoint& screenPos) {
    SchematicScene* scene = currentScene();
    if (!scene || !shownCell_ || !shownCell_->graphs.count(graphId)) return;
    const QString current = shownCell_->graphs.at(graphId).display;
    QMenu menu;
    menu.addAction(tr("Open %1 (traces, scale, markers)").arg(current), this, [this, current] { showDisplay(current); });
    menu.addAction(tr("Rename graph…"), this, [this, graphId] { renameGraph(graphId); });
    QMenu* show = menu.addMenu(tr("Show"));
    for (const auto& [name, window] : displays_) {
        QAction* a = show->addAction(name, this, [scene, graphId, name = name] { scene->setGraphDisplay(graphId, name); });
        a->setCheckable(true);
        a->setChecked(name == current);
    }
    menu.addSeparator();
    menu.addAction(tr("Remove graph"), this, [scene, graphId] { scene->removeGraph(graphId); });
    menu.exec(screenPos);
}

// ---- Text blocks and images --------------------------------------------------------------

QPointF MainWindow::viewCentre() const { return view_->mapToScene(view_->viewport()->rect().center()); }

void MainWindow::addText(const QPointF& position) {
    MarkdownDialog dialog({}, this);
    if (dialog.exec() == QDialog::Accepted) currentScene()->addText(dialog.markdown(), position);
}

void MainWindow::editText(int noteId) {
    MarkdownDialog dialog(shownCell_->notes.at(noteId).markdown, this);
    if (dialog.exec() == QDialog::Accepted) currentScene()->setText(noteId, dialog.markdown());
}

/// The clipboard holds either an image (screenshot, browser) or image files copied in a file manager.
void MainWindow::pasteImage(const QPointF& position) {
    SchematicScene* scene = currentScene();
    const QMimeData* clipboard = QGuiApplication::clipboard()->mimeData();
    if (!scene || !clipboard) return;
    auto add = [&](const QImage& image) {
        QByteArray png;
        QBuffer buffer(&png);
        return !image.isNull() && buffer.open(QIODevice::WriteOnly) && image.save(&buffer, "PNG") && scene->addImage(png, position);
    };
    bool pasted = false;
    for (const QUrl& url : clipboard->urls()) {
        if (!url.isLocalFile()) continue;
        QImageReader reader(url.toLocalFile());
        reader.setAutoTransform(true);
        const QByteArray format = reader.format();
        QFile file(url.toLocalFile());
        // PNG and JPEG files are kept as they are, other formats become PNG.
        if ((format == "png" || format == "jpeg") && file.open(QIODevice::ReadOnly)) pasted = scene->addImage(file.readAll(), position) || pasted;
        else pasted = add(reader.read()) || pasted;
    }
    if (!pasted && clipboard->hasImage()) pasted = add(qvariant_cast<QImage>(clipboard->imageData()));
    if (!pasted) statusBar()->showMessage(tr("The clipboard has nothing that can be pasted here"), 4000);
}

void MainWindow::showNoteMenu(int noteId, const QPoint& screenPos) {
    const bool image = shownCell_->notes.at(noteId).isImage();
    QMenu menu;
    if (!image) menu.addAction(tr("Edit text…"), this, [this, noteId] { editText(noteId); });
    menu.addAction(image ? tr("Remove image") : tr("Remove text block"), this, [this, noteId] { currentScene()->removeNote(noteId); });
    menu.exec(screenPos);
}

void MainWindow::showSheetMenu(const QPointF& position, const QPoint& screenPos) {
    QMenu menu;
    menu.addAction(tr("Add text block…"), this, [this, position] { addText(position); });
    menu.addAction(tr("Paste image"), this, [this, position] { pasteImage(position); });
    menu.exec(screenPos);
}

void MainWindow::paintGraph(const SchematicScene* scene, const QString& name, QPainter& painter, const QSize& size) {
    if (scene == currentScene()) {
        const auto it = displays_.find(name);
        if (it != displays_.end()) it->second->visiblePlot()->paintOnSheet(painter, size);
        return;
    }
    // Another cell, in the PDF: the displays hold the open cell, so make one for this drawing.
    for (std::size_t i = 0; i < views_.size(); ++i) {
        if (views_[i].scene != scene) continue;
        const auto window = createDisplay(name, project_.cell(static_cast<int>(i)));
        feedDisplay(*window, name, views_[i]);
        window->visiblePlot()->paintOnSheet(painter, size);
    }
}

/// The display window with this name; created (hidden, with the cell's stored settings) on first use.
InstrumentDisplay* MainWindow::display(const QString& name) {
    const auto it = displays_.find(name);
    if (it != displays_.end()) return it->second;
    InstrumentDisplay* window = (shownCell_ ? createDisplay(name, *shownCell_) : createDisplay(name, {})).release();
    platform::setUpWindow(window, this);
    if (displayGeometry_.count(name)) window->restoreGeometry(displayGeometry_[name]);
    // Graphs on the sheet follow the display.
    auto redraw = [this, name] {
        if (SchematicScene* scene = currentScene()) scene->updateGraphs(name);
    };
    connect(window->plot(), &SpectrumPlot::markersChanged, this, redraw);
    connect(window->plot(), &SpectrumPlot::scaleChanged, this, redraw);
    connect(window, &InstrumentDisplay::placeRequested, this, [this, name] { placeGraph(name); });
    connect(window, &InstrumentDisplay::closedByUser, this, [this, name] { onDisplayClosed(name); });
    displays_[name] = window;
    updateDisplayTitles();
    return window;
}

void MainWindow::removeDisplay(const QString& name) {
    InstrumentDisplay* window = displays_.at(name);
    displayGeometry_[name] = window->saveGeometry();
    displays_.erase(name);
    window->hide();
    window->deleteLater();
}

void MainWindow::addDisplay(const QString& prefix) {
    if (!shownCell_) return;
    const std::set<QString> taken = displayNames();
    int number = 1;
    while (taken.count(QString("%1 %2").arg(prefix).arg(number))) ++number;
    const QString name = QString("%1 %2").arg(prefix).arg(number);
    shownCell_->displays[name] = QJsonObject{{"added", true}};
    updateDisplays();
    showDisplay(name);
}

void MainWindow::showDisplay(const QString& name) {
    CellView* v = currentView();
    if (!v) return;
    InstrumentDisplay* window = display(name);
    v->openDisplays.insert(name);
    window->show();
    window->raise();
}

/// A closed display stays in the Displays menu, except one the user added and left without traces.
void MainWindow::onDisplayClosed(const QString& name) {
    if (CellView* v = currentView()) v->openDisplays.erase(name);
    if (!shownCell_ || !shownCell_->displays.value(name).toObject().value("added").toBool()) return;
    if (isOnSheet(name) || hasOwnTraces(displays_.at(name)->state()) || displays_.at(name)->hasTraces()) return;
    shownCell_->displays.remove(name);
    updateDisplays();
}

/// After Run: opens every display of a type that shows a trace, or the first one if none does. A display
/// with a graph on the sheet is visible already, so its window is left as it is.
void MainWindow::openDisplaysWithTraces(const QString& prefix) {
    std::vector<QString> names;
    bool visible = false;
    for (const auto& [name, window] : displays_) {
        if (!name.startsWith(prefix) || !window->hasTraces()) continue;
        if (isOnSheet(name)) visible = true;
        else names.push_back(name);
    }
    if (names.empty() && !visible) names.push_back(prefix + " 1");
    for (auto it = names.rbegin(); it != names.rend(); ++it) showDisplay(*it);  // the first one ends up on top
}

void MainWindow::storeDisplays() {
    if (!shownCell_) return;
    QJsonObject stored;
    for (const auto& [name, window] : displays_) {
        QJsonObject state = window->state();
        // Forget deleted blocks: a reloaded project may give their id to a new one.
        QJsonObject ticks = state["traces"].toObject();
        for (const QString& key : ticks.keys()) {
            if (!shownCell_->circuit.block(key.section('/', 0, 0).toInt())) ticks.remove(key);
        }
        if (ticks.isEmpty()) state.remove("traces");
        else state["traces"] = ticks;
        if (shownCell_->displays.value(name).toObject().value("added").toBool()) state["added"] = true;
        if (!state.isEmpty()) stored[name] = state;
    }
    shownCell_->displays = stored;
}

void MainWindow::updateDisplayTitles() {
    if (!shownCell_) return;
    for (auto& [name, window] : displays_) window->setWindowTitle(QString("%1 - %2 - RF-Forge").arg(name, shownCell_->name));
}

void MainWindow::populateDisplaysMenu() {
    displaysMenu_->clear();
    for (const auto& [name, window] : displays_) {
        QAction* a = displaysMenu_->addAction(name);
        a->setCheckable(true);
        a->setChecked(window->isVisible());
        connect(a, &QAction::triggered, this, [this, name = name](bool open) {
            if (open) showDisplay(name);
            else display(name)->close();
        });
    }
    displaysMenu_->addSeparator();
    const SchematicScene* scene = currentScene();
    if (scene && scene->circuit().level() == CellLevel::System) {
        displaysMenu_->addAction(tr("New &spectrum display"), this, [this] { addDisplay(kSpectrum); });
    }
    displaysMenu_->addAction(tr("New &network display"), this, [this] { addDisplay(kNetwork); });
    if (scene && scene->circuit().level() == CellLevel::System) {
        displaysMenu_->addAction(tr("New n&oise figure display"), this, [this] { addDisplay(kNoise); });
        displaysMenu_->addAction(tr("New &intercept display"), this, [this] { addDisplay(kIntercept); });
    }
    displaysMenu_->addSeparator();
    displaysMenu_->addAction(tr("&Bring all to front"), this, [this] {
        for (const auto& [name, window] : displays_) {
            if (window->isVisible()) window->raise();
        }
    });
}

/// Offers every trace of the cell to every display of its type, creates displays that are now in use
/// and removes the ones that are not.
void MainWindow::updateDisplays() {
    const CellView* v = currentView();
    cascadePanel_->setResults(v ? analyzeCascades(v->scene->circuit()) : std::vector<CascadeResult>());  // needs no simulation

    const std::set<QString> names = displayNames();
    std::vector<QString> unused;
    for (const auto& [name, window] : displays_) {
        if (!names.count(name)) unused.push_back(name);
    }
    for (const QString& name : unused) removeDisplay(name);
    for (const QString& name : names) {
        InstrumentDisplay* window = display(name);
        if (v) feedDisplay(*window, name, *v);
    }
}

void MainWindow::feedDisplay(InstrumentDisplay& window, const QString& name, const CellView& v) {
    const Circuit& circuit = v.scene->circuit();
    if (auto* network = qobject_cast<SParamView*>(&window)) {
        std::vector<SParamView::Source> sources;
        for (const SParamSweep& sweep : v.network.sweeps) {
            const Block* analyzer = circuit.block(sweep.analyzerId);
            if (analyzer) sources.push_back({sweep, analyzer->text("display") == name});
        }
        network->setSources(sources);
    } else if (auto* noise = qobject_cast<NoiseView*>(&window)) {
        std::vector<NoiseView::Source> sources;
        for (const NoiseSweep& sweep : v.noise.sweeps) {
            const Block* analyzer = circuit.block(sweep.analyzerId);
            if (analyzer) sources.push_back({sweep, analyzer->text("display") == name});
        }
        noise->setSources(sources);
    } else if (auto* intercept = qobject_cast<InterceptView*>(&window)) {
        std::vector<InterceptView::Source> sources;
        for (const InterceptResult& result : v.intercepts.results) {
            const Block* meter = circuit.block(result.meterId);
            if (meter) sources.push_back({result, meter->text("display") == name});
        }
        intercept->setSources(sources);
    } else if (auto* spectrum = qobject_cast<SpectrumDisplay*>(&window)) {
        QVector<SpectrumDisplay::Source> sources;
        for (const auto& block : circuit.blocks()) {
            const auto* scope = dynamic_cast<const ScopeBlock*>(block.get());
            if (!scope) continue;
            const auto cached = v.spectra.find(block->id());
            if (cached == v.spectra.end()) continue;  // new/rewired scope: needs a re-run

            SpectrumDisplay::Source source;
            source.trace = {block->id(), block->name(), cached->second, traceColor(block->id()), {}};
            source.shownByDefault = scope->isShown() && scope->displayName() == name;
            const ChannelPlan plan = scope->channelPlan();
            if (plan.enabled) {
                const ChannelMeasurement m = measureChannels(cached->second, plan);
                for (const ChannelResult& c : m.channels) {
                    if (!c.inSpan) continue;
                    source.trace.bands.append({c.centerHz - c.bandwidthHz / 2.0, c.centerHz + c.bandwidthHz / 2.0,
                                               c.isMain, c.isMain ? QString("CH") : c.label});
                }
                const auto evm = v.evm.find(block->id());
                const bool hasEvm = scope->measuresEvm() && evm != v.evm.end() && evm->second.valid;
                const QString value = hasEvm ? QString("%1 %").arg(100.0 * evm->second.result.evm, 0, 'f', 2) : QString();
                source.measurements.append({block->name(), source.trace.color, m, value});
                if (hasEvm) {
                    source.constellation.append({QString("%1: EVM %2").arg(block->name(), value), source.trace.color,
                                                 evm->second.result.points, evm->second.result.qamOrder, evm->second.result.evm});
                }
            }
            sources.append(source);
        }
        spectrum->setSources(sources);
    }
}

// ---- Reacting to edits -------------------------------------------------------------------------

/// Repeats the last analysis of the current cell shortly after a change (debounced by a timer).
void MainWindow::scheduleRerun() {
    CellView* v = currentView();
    if (!v || v->lastRun == RunKind::None) return;
    if (v->lastRun != RunKind::Network || !autoRunAction_->isChecked()) clearReadings(*v);
    if (!autoRunAction_->isChecked()) {
        statusBar()->showMessage(tr("Circuit changed - press F5 (spectrum) or F6 (network) to re-run"));
        return;
    }
    rerunTimer_->start();  // restarts the countdown while the user keeps editing
}

void MainWindow::onCircuitEdited() {
    if (currentScene()->circuit().level() == CellLevel::Circuit) ++circuitRevision_;
    refreshTree();
    updateDisplays();  // removed scopes etc. apply immediately
    scheduleRerun();
}

void MainWindow::onParameterChanged(const QString& key) {
    if (SchematicScene* scene = currentScene()) {
        scene->refreshBlocks();
        if (scene->circuit().level() == CellLevel::Circuit) ++circuitRevision_;
    }
    if (key == "name" || key == "cell") refreshTree();
    updateDisplays();
    if (const Block* block = properties_->block(); block && (key == "display" || key == "visible")) {
        // The user decided in the properties: this replaces earlier ticks in the trace lists.
        for (auto& [name, window] : displays_) window->resetTraceChoice(block->id());
        if (key == "display") {  // show where the trace went
            const QString name = block->text("display");
            if (displays_.count(name) && displays_[name]->hasTraces()) showDisplay(name);
        }
    }
    // These only change how results are shown or measured, not the simulated signals.
    static const QSet<QString> presentationOnly = {"name", "display", "visible", "channelPreset", "channelOffsetMHz", "adjCount",
                                                    "channelBwMHz", "adjSpacingMHz", "adjBwMHz", "channelReference"};
    const auto* scope = dynamic_cast<const ScopeBlock*>(properties_->block());
    const bool movesEvm = scope && scope->measuresEvm() && (key == "channelPreset" || key == "channelOffsetMHz" || key == "channelReference");
    if (!presentationOnly.contains(key) || movesEvm) scheduleRerun();
}

// ---- Project files --------------------------------------------------------------

void MainWindow::updateTitle() {
    setWindowTitle(QString("RF-Forge - %1%2[*]")
                       .arg(project_.name(), platform::kIsWeb || currentFile_.isEmpty() ? QString() : " (" + currentFile_ + ")"));
    setWindowModified(current_ != saved_);
    platform::setUnsavedChanges(current_ != saved_);
}

void MainWindow::newProject() {
    if (!mayDiscardChanges()) return;
    destroyCellViews();
    project_ = Project();
    project_.addCell("Cell 1");
    currentFile_.clear();
    rebuildCellViews(0);
    resetHistory();
}

/// Loads a project from a file or from the embedded resources.
bool MainWindow::loadProjectFile(const QString& path, bool isExample) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (!isExample) QMessageBox::warning(this, tr("Open"), tr("Cannot read %1").arg(path));
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (doc.isNull()) {
        QMessageBox::warning(this, tr("Open"), tr("Invalid file: %1").arg(parseError.errorString()));
        return false;
    }
    Project loaded;
    QString error;
    if (!loaded.fromJson(doc.object(), &error)) {
        QMessageBox::warning(this, tr("Open"), error);
        return false;
    }
    if (loaded.name() == "Untitled") loaded.setName(QFileInfo(path).baseName());

    Block::setDataDirectory(isExample ? QString() : QFileInfo(path).absolutePath());  // for relative S-parameter files
    destroyCellViews();  // scenes must go before the circuits they edit
    project_ = std::move(loaded);
    const QJsonObject& s = project_.settings;
    if (s.contains("fftSize")) fftSizeCombo_->setCurrentText(QString::number(s["fftSize"].toInt(8192)));
    displayGeometry_.clear();
    const QJsonObject windows = s["displayWindows"].toObject();
    for (auto it = windows.begin(); it != windows.end(); ++it) {
        displayGeometry_[it.key()] = QByteArray::fromBase64(it.value().toString().toLatin1());
    }
    currentFile_ = (!isExample && path.endsWith(".rfproj")) ? path : QString();  // examples and legacy files are saved as new projects
    rebuildCellViews(0);
    resetHistory();
    return true;
}

void MainWindow::openProject() {
    if (!mayDiscardChanges()) return;
    platform::openFile(this, tr("Open project"), kOpenFilter, [this](const QString& path) { loadProjectFile(path, false); });
}

bool MainWindow::saveProject() { return currentFile_.isEmpty() ? saveProjectAs() : saveTo(currentFile_); }

bool MainWindow::saveProjectAs() {
    QString path = platform::pathToSave(this, tr("Save project"), project_.name() + ".rfproj", kSaveFilter);
    if (path.isEmpty()) return false;
    if (!path.endsWith(".rfproj")) path += ".rfproj";
    project_.setName(QFileInfo(path).baseName());
    return saveTo(path);
}

bool MainWindow::saveTo(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        QMessageBox::warning(this, tr("Save"), tr("Cannot write %1").arg(path));
        return false;
    }
    checkpoint();
    storeDisplays();
    for (const auto& [name, window] : displays_) displayGeometry_[name] = window->saveGeometry();
    QJsonObject windows;
    for (const auto& [name, geometry] : displayGeometry_) windows[name] = QString::fromLatin1(geometry.toBase64());
    project_.settings["fftSize"] = fftSizeCombo_->currentData().toInt();  // "rangeDb" (default range) is kept as loaded
    project_.settings["displayWindows"] = windows;
    file.write(QJsonDocument(project_.toJson()).toJson());
    file.close();
    platform::finishSaving(path);
    currentFile_ = path;
    saved_ = current_;
    Block::setDataDirectory(QFileInfo(path).absolutePath());
    refreshTree();  // the project may have a new name
    updateTitle();
    statusBar()->showMessage(tr("Saved %1").arg(platform::kIsWeb ? QFileInfo(path).fileName() : path), 3000);
    return true;
}

// ---- Undo and unsaved changes ------------------------------------------------------

QJsonArray MainWindow::snapshot() const {
    QJsonArray cells;
    for (int i = 0; i < project_.cellCount(); ++i) {
        QJsonObject cell = project_.cell(i).toJson();
        cell.remove("displays");
        cells.append(cell);
    }
    return cells;
}

void MainWindow::checkpoint() {
    checkpointTimer_->stop();
    const QJsonArray now = snapshot();
    if (now == current_) return;
    undo_.push_back(current_);
    if (undo_.size() > 100) undo_.erase(undo_.begin());
    redo_.clear();
    current_ = now;
    updateTitle();
}

void MainWindow::resetHistory() {
    if (checkpointTimer_) checkpointTimer_->stop();
    undo_.clear();
    redo_.clear();
    current_ = saved_ = snapshot();
    updateTitle();
}

bool MainWindow::hasUnsavedChanges() {
    checkpoint();
    return current_ != saved_;
}

/// Every edit ends with the release of a button or a key, whatever widget or dialog it was made in.
bool MainWindow::eventFilter(QObject* object, QEvent* event) {
    if (event->type() == QEvent::MouseButtonRelease || event->type() == QEvent::KeyRelease || event->type() == QEvent::Wheel) checkpointTimer_->start();
    // Some browsers hand over the contents of the clipboard after Ctrl+V without the key press that runs the shortcut.
    if (platform::kIsWeb && object == view_ && event->type() == QEvent::KeyRelease) {
        const auto* key = static_cast<QKeyEvent*>(event);
        if (key->key() == Qt::Key_V && key->modifiers() == Qt::ControlModifier && (!lastPaste_.isValid() || lastPaste_.elapsed() > 1000)) paste();
    }
    return QMainWindow::eventFilter(object, event);
}

void MainWindow::undo() {
    checkpoint();
    stepHistory(undo_, redo_);
}

void MainWindow::redo() {
    checkpoint();
    stepHistory(redo_, undo_);
}

void MainWindow::stepHistory(std::vector<QJsonArray>& from, std::vector<QJsonArray>& to) {
    if (from.empty()) return;
    const QJsonArray target = from.back();
    from.pop_back();
    to.push_back(current_);
    restore(target);
    current_ = snapshot();
    updateTitle();
}

void MainWindow::restore(const QJsonArray& cells) {
    storeDisplays();
    auto level = [](const QJsonValue& cell) { return cell["circuit"]["level"].toString() == "circuit" ? CellLevel::Circuit : CellLevel::System; };
    std::vector<int> changed;
    bool sameCells = cells.size() == project_.cellCount();
    for (int i = 0; sameCells && i < cells.size(); ++i) {
        sameCells = level(cells[i]) == project_.cell(i).circuit.level();
        if (cells[i] != current_[i]) changed.push_back(i);
    }
    ++circuitRevision_;
    if (!sameCells) {  // a cell was added or deleted
        std::map<QString, QJsonObject> displays;
        for (int i = 0; i < project_.cellCount(); ++i) displays[project_.cell(i).name] = project_.cell(i).displays;
        QJsonObject root = project_.toJson();
        root["cells"] = cells;
        Project restored;
        if (!restored.fromJson(root, nullptr)) return;
        for (int i = 0; i < restored.cellCount(); ++i) restored.cell(i).displays = displays[restored.cell(i).name];
        const int open = std::clamp(currentCell_, 0, restored.cellCount() - 1);
        destroyCellViews();
        project_ = std::move(restored);
        rebuildCellViews(open);
        return;
    }
    if (changed.empty()) return;

    for (int i : changed) project_.cell(i).name = cells[i]["name"].toString();
    for (const CellLevel turn : {CellLevel::Circuit, CellLevel::System}) {  // circuit-level cells define the ports of the blocks that use them
        for (int i : changed) {
            if (level(cells[i]) != turn) continue;
            CellView& v = views_[static_cast<std::size_t>(i)];
            v.scene->restore(cells[i].toObject());
            v.result = {};  // its signals belong to wires that were made anew
        }
    }
    refreshTree();
    if (std::find(changed.begin(), changed.end(), currentCell_) == changed.end()) return selectCell(changed.front());  // show what changed
    const QSignalBlocker blocker(bandwidthBox_);
    bandwidthBox_->setValue(currentScene()->circuit().simulatedBandwidthHz() / 1e6);
    updateDisplays();
    updateDisplayTitles();
    scheduleRerun();
}

bool MainWindow::mayDiscardChanges() {
    if (!hasUnsavedChanges()) return true;
    const auto answer = QMessageBox::question(this, tr("Unsaved changes"), tr("Save the changes to \"%1\"?").arg(project_.name()),
                                              QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    return answer == QMessageBox::Discard || (answer == QMessageBox::Save && saveProject());
}

void MainWindow::closeEvent(QCloseEvent* event) {
    event->setAccepted(mayDiscardChanges());
}

// ---- Copy and paste ------------------------------------------------------------------

void MainWindow::copy() {
    const QByteArray copied = currentScene() ? currentScene()->copySelection() : QByteArray();
    if (copied.isEmpty()) return;
    auto* data = new QMimeData;
    data->setData(kBlocksMimeType, copied);
    if (platform::kIsWeb) {  // browsers pass on only text and images, and report no paste if there is neither
        copied_ = copied;
        data->setText(tr("RF-Forge blocks"));
    }
    QGuiApplication::clipboard()->setMimeData(data);
}

void MainWindow::cut() {
    copy();
    if (SchematicScene* scene = currentScene()) scene->deleteSelection();
}

void MainWindow::paste() {
    SchematicScene* scene = currentScene();
    if (!scene) return;
    lastPaste_.start();
    const QPoint mouse = view_->viewport()->mapFromGlobal(QCursor::pos());
    const QPointF position = view_->viewport()->rect().contains(mouse) ? view_->mapToScene(mouse) : viewCentre();
    const QMimeData* clipboard = QGuiApplication::clipboard()->mimeData();
    QByteArray copied = clipboard ? clipboard->data(kBlocksMimeType) : QByteArray();
    if (copied.isEmpty() && !(clipboard && clipboard->hasImage())) copied = copied_;
    if (copied.isEmpty()) return pasteImage(position);
    if (!scene->paste(copied, position)) {
        statusBar()->showMessage(tr("These blocks belong to the other type of cell (system or circuit level)"), 4000);
    }
}

// ---- PDF --------------------------------------------------------------------------

bool MainWindow::openProjectFile(const QString& path) { return loadProjectFile(path, path.startsWith(":/")); }

void MainWindow::exportPdf() {
    QString path = platform::pathToSave(this, tr("Export PDF"), project_.name() + ".pdf", "PDF (*.pdf)");
    if (path.isEmpty()) return;
    if (!path.endsWith(".pdf", Qt::CaseInsensitive)) path += ".pdf";
    QString error;
    if (exportPdfTo(path, &error)) {
        platform::finishSaving(path);
        statusBar()->showMessage(tr("Sheets printed to %1").arg(platform::kIsWeb ? QFileInfo(path).fileName() : path), 6000);
    } else QMessageBox::warning(this, tr("Export PDF"), error);
}

bool MainWindow::exportPdfTo(const QString& path, QString* error) {
    // QPdfWriter does not tell that it cannot open the file, so check it first.
    if (!QFile(path).open(QIODevice::WriteOnly)) {
        if (error) *error = tr("Cannot write %1").arg(path);
        return false;
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    // The graphs on the sheets need results: get those that are missing or out of date.
    for (int i = 0; i < project_.cellCount(); ++i) {
        CellView& v = views_[static_cast<std::size_t>(i)];
        v.scene->refreshBlocks();
        if (project_.cell(i).graphs.empty()) continue;
        const Circuit& circuit = project_.cell(i).circuit;
        auto has = [&](Block::Kind kind) {
            return std::any_of(circuit.blocks().begin(), circuit.blocks().end(), [&](const auto& b) { return b->kind() == kind; });
        };
        const bool outdated = isOutdated(v);
        if (has(Block::Kind::Scope) && (v.spectra.empty() || outdated)) simulateCell(v);
        if (has(Block::Kind::Analyzer) && (v.network.sweeps.empty() || outdated)) v.network = rf::runNetworkAnalysis(circuit);
        if (has(Block::Kind::NoiseAnalyzer) && (v.noise.sweeps.empty() || outdated)) v.noise = rf::runNoiseAnalysis(circuit);
        if (has(Block::Kind::InterceptMeter) && (v.intercepts.results.empty() || outdated)) {
            v.intercepts = rf::runInterceptAnalysis(circuit);
            showReadings(v);
        }
    }
    storeDisplays();  // graphs on the sheets of all cells are drawn with these settings
    updateDisplays();

    // One page per cell, as large as its sheet.
    QPdfWriter writer(path);
    writer.setResolution(150);
    writer.setTitle(project_.name());
    writer.setCreator("RF-Forge");
    QPainter painter;
    for (int i = 0; i < project_.cellCount(); ++i) {
        SchematicScene* scene = views_[static_cast<std::size_t>(i)].scene;
        const QString& size = project_.cell(i).sheet.size;
        const auto paper = size == "A4" ? QPageSize::A4 : size == "A2" ? QPageSize::A2 : size == "A1" ? QPageSize::A1 : QPageSize::A3;
        writer.setPageLayout(QPageLayout(QPageSize(paper), QPageLayout::Landscape, QMarginsF()));
        if (i == 0) painter.begin(&writer);
        else writer.newPage();
        scene->clearSelection();
        // Fill the page to its very edges (one dot more, as its size is rounded), or the shadow around the sheet shows.
        scene->render(&painter, QRectF(0, 0, writer.width() + 1, writer.height() + 1), scene->sheetRect(), Qt::IgnoreAspectRatio);
    }
    painter.end();
    QApplication::restoreOverrideCursor();
    return true;
}

// ---- Parameter sweep ------------------------------------------------------------------

void MainWindow::showSweep() {
    if (!sweep_) {
        sweep_ = new SweepWindow;
        platform::setUpWindow(sweep_, this);
    }
    sweep_->setFftSize(static_cast<std::size_t>(fftSizeCombo_->currentData().toInt()));
    sweep_->setCell(shownCell_);
    sweep_->show();
    sweep_->raise();
    sweep_->activateWindow();
}

// ---- Help ----------------------------------------------------------------------------

void MainWindow::showExamples() {
    if (!examples_) {
        examples_ = new ExampleBrowser;
        platform::setUpWindow(examples_, this, /*large=*/true);
        connect(examples_, &ExampleBrowser::openRequested, this, [this](const QString& example, int cell) {
            if (!mayDiscardChanges() || !loadProjectFile(":/examples/" + example + ".rfproj", true)) return;
            if (cell < project_.cellCount()) selectCell(cell);
            raise();
            activateWindow();
        });
        connect(examples_, &ExampleBrowser::manualRequested, this, &MainWindow::openDocumentation);
    }
    examples_->show();
    examples_->raise();
    examples_->activateWindow();
}

void MainWindow::openDocumentation(const QString& page) {
    if (platform::openManual(page)) return;
    QMessageBox::information(this, tr("Documentation"), tr("The HTML documentation (docs/html/%1) was not found next to the program.").arg(page));
}

void MainWindow::about() {
    QMessageBox::about(this, tr("About RF-Forge"),
                       tr("<b>RF-Forge</b><br>Block-diagram simulation of RF and communication systems: "
                          "spectra, noise, nonlinearity, S-parameters, link budgets.<br><br>"
                          "Press F1 for the documentation, or click Examples on the toolbar.<br><br>"
                          "Copyright © 2026-2027 Andrés Martínez-Mera. Free software without any warranty, under the GNU General Public License, "
                          "version 3 or later. <a href=\"https://github.com/andresmmera/RF-Forge\">Source code and licence</a>."));
}

}  // namespace rf
