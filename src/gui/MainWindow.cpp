#include "gui/MainWindow.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QJsonDocument>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSet>
#include <QSpinBox>
#include <QSplitter>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

#include "blocks/NetworkAnalyzerBlock.h"
#include "blocks/ScopeBlock.h"
#include "dsp/ChannelMeasurement.h"
#include "gui/BlockItem.h"
#include "gui/CascadePanel.h"
#include "gui/PropertyEditor.h"
#include "gui/ReportExporter.h"
#include "gui/Ribbon.h"
#include "gui/SParamView.h"
#include "gui/SchematicScene.h"
#include "gui/SchematicView.h"
#include "gui/SheetDialog.h"
#include "gui/SpectrumDisplay.h"
#include "gui/SpectrumPlot.h"

namespace rf {
namespace {

/// Each scope keeps the same colour for its whole life (chosen by block id).
QColor traceColor(int blockId) {
    static const QList<QColor> colors = {"#1f77b4", "#d62728", "#2ca02c", "#ff7f0e",
                                         "#9467bd", "#8c564b", "#e377c2", "#17becf"};
    return colors[blockId % colors.size()];
}

const char* const kOpenFilter = "RF project (*.rfproj *.rfsim)";
const char* const kSaveFilter = "RF project (*.rfproj)";
const char* const kStartupExample = ":/examples/01_lte_transmitter_linearity.rfproj";

}  // namespace

MainWindow::MainWindow() {
    resize(1560, 980);
    createLayout();
    createActions();

    connect(properties_, &PropertyEditor::parameterChanged, this, &MainWindow::onParameterChanged);
    if (!loadProjectFile(kStartupExample, true)) newProject();
    updateTitle();
}

// ---- UI construction --------------------------------------------------------

void MainWindow::createLayout() {
    // Ribbon + cell tabs + schematic sheet.
    ribbon_ = new Ribbon;
    connect(ribbon_, &Ribbon::blockRequested, this, [this](const QString& typeName) {
        if (SchematicScene* scene = currentScene()) {
            const QPointF centre = view_->mapToScene(view_->viewport()->rect().center());
            scene->addBlock(typeName, centre);
        }
    });

    cellTabs_ = new QTabBar;
    cellTabs_->setExpanding(false);
    cellTabs_->setMovable(false);
    cellTabs_->setMinimumHeight(30);  // otherwise the layout can collapse the (initially empty) bar
    cellTabs_->setContextMenuPolicy(Qt::CustomContextMenu);
    auto* addCellButton = new QToolButton;
    addCellButton->setText("+");
    addCellButton->setToolTip(tr("New cell"));
    connect(addCellButton, &QToolButton::clicked, this, &MainWindow::newCell);
    connect(cellTabs_, &QTabBar::currentChanged, this, &MainWindow::onCellSelected);
    connect(cellTabs_, &QTabBar::tabBarDoubleClicked, this, [this](int) { renameCell(); });
    connect(cellTabs_, &QTabBar::customContextMenuRequested, this, [this](const QPoint& pos) {
        const int tab = cellTabs_->tabAt(pos);
        if (tab < 0) return;
        cellTabs_->setCurrentIndex(tab);
        QMenu menu;
        menu.addAction(tr("Rename…"), this, &MainWindow::renameCell);
        menu.addAction(tr("Sheet properties…"), this, &MainWindow::editSheet);
        menu.addAction(tr("Duplicate"), this, &MainWindow::duplicateCell);
        menu.addAction(tr("Delete"), this, &MainWindow::deleteCell);
        menu.exec(cellTabs_->mapToGlobal(pos));
    });

    view_ = new SchematicView;

    auto* tabRow = new QHBoxLayout;
    tabRow->setContentsMargins(0, 0, 0, 0);
    tabRow->addWidget(addCellButton);
    tabRow->addWidget(cellTabs_, 1);
    auto* schematic = new QWidget;
    auto* schematicLayout = new QVBoxLayout(schematic);
    schematicLayout->setContentsMargins(0, 0, 0, 0);
    schematicLayout->setSpacing(2);
    schematicLayout->addWidget(ribbon_);
    schematicLayout->addLayout(tabRow);
    schematicLayout->addWidget(view_, 1);

    setCentralWidget(schematic);

    // Instruments: display windows are dock widgets, tabbed at the bottom. They can be dragged out
    // and floated, or placed side by side. "Spectrum 1" and "Network 1" always exist.
    cascadePanel_ = new CascadePanel;
    logView_ = new QPlainTextEdit;
    logView_->setReadOnly(true);
    logView_->setMaximumBlockCount(500);
    spectrumDisplay("Spectrum 1");
    networkDisplay("Network 1");
    for (auto [title, widget] : {std::pair<QString, QWidget*>{"Cascade", cascadePanel_}, {"Log", logView_}}) {
        auto* dock = new QDockWidget(title, this);
        dock->setObjectName("dock_" + title);
        dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
        dock->setWidget(widget);
        addBottomDock(dock);
    }
    spectrumDocks_["Spectrum 1"]->raise();
    resizeDocks({bottomAnchor_}, {400}, Qt::Vertical);

    // Right: property editor.
    properties_ = new PropertyEditor;
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setWidget(properties_);
    auto* propertiesDock = new QDockWidget(tr("Properties"), this);
    propertiesDock->setWidget(scroll);
    propertiesDock->setMinimumWidth(290);
    addDockWidget(Qt::RightDockWidgetArea, propertiesDock);
    resizeDocks({propertiesDock}, {330}, Qt::Horizontal);
}

void MainWindow::createActions() {
    auto* file = menuBar()->addMenu(tr("&File"));
    auto* cell = menuBar()->addMenu(tr("&Cell"));
    auto* viewMenu = menuBar()->addMenu(tr("&View"));
    auto* sim = menuBar()->addMenu(tr("&Simulation"));
    auto* help = menuBar()->addMenu(tr("&Help"));
    auto* toolbar = addToolBar(tr("Main"));
    toolbar->setMovable(false);

    auto addAction = [&](QMenu* menu, const QString& text, const QKeySequence& key, auto slot, bool onToolbar) {
        QAction* a = menu->addAction(text, this, slot);
        a->setShortcut(key);
        if (onToolbar) toolbar->addAction(a);
        return a;
    };
    addAction(file, tr("&New project"), QKeySequence::New, &MainWindow::newProject, true);
    addAction(file, tr("&Open project…"), QKeySequence::Open, &MainWindow::openProject, true);
    examplesMenu_ = file->addMenu(tr("Open e&xample"));
    populateExamplesMenu();
    addAction(file, tr("&Save project"), QKeySequence::Save, &MainWindow::saveProject, true);
    file->addAction(tr("Save project &as…"), this, &MainWindow::saveProjectAs);
    file->addSeparator();
    addAction(file, tr("Export &report (PDF)…"), QKeySequence(Qt::CTRL | Qt::Key_P), &MainWindow::exportPdf, true);
    file->addSeparator();
    file->addAction(tr("&Quit"), QKeySequence::Quit, this, &QWidget::close);

    addAction(cell, tr("&New cell"), QKeySequence(), &MainWindow::newCell, false);
    addAction(cell, tr("&Duplicate cell"), QKeySequence(), &MainWindow::duplicateCell, false);
    addAction(cell, tr("&Rename cell…"), QKeySequence(Qt::Key_F2), &MainWindow::renameCell, false);
    addAction(cell, tr("&Sheet properties (title block)…"), QKeySequence(Qt::Key_F4), &MainWindow::editSheet, false);
    addAction(cell, tr("D&elete cell"), QKeySequence(), &MainWindow::deleteCell, false);

    viewMenu->addAction(tr("Zoom to &content"), QKeySequence(Qt::CTRL | Qt::Key_9), this, [this] {
        if (SchematicScene* s = currentScene()) view_->fitArea(s->itemsBoundingRect().adjusted(-60, -60, 60, 60));
    });
    viewMenu->addAction(tr("Zoom to fit &sheet"), QKeySequence(Qt::CTRL | Qt::Key_0), this, [this] {
        if (SchematicScene* s = currentScene()) view_->fitArea(s->sheetRect().adjusted(-20, -20, 20, 20));
    });
    viewMenu->addAction(tr("Zoom &in"), QKeySequence::ZoomIn, this, [this] { view_->zoomBy(1.25); });
    viewMenu->addAction(tr("Zoom &out"), QKeySequence::ZoomOut, this, [this] { view_->zoomBy(0.8); });

    toolbar->addSeparator();
    addAction(sim, tr("&Run spectrum (time domain)"), Qt::Key_F5, &MainWindow::runSimulation, true)
        ->setToolTip(tr("Run the time-domain simulation of this cell (F5)"));
    addAction(sim, tr("Run &network analysis (S-parameters)"), Qt::Key_F6, &MainWindow::runNetworkAnalysis, true)
        ->setToolTip(tr("Sweep S-parameters for the Network Analyzer blocks of this cell (F6)"));
    autoRunAction_ = sim->addAction(tr("&Auto re-run after changes"));
    autoRunAction_->setCheckable(true);
    autoRunAction_->setChecked(true);
    autoRunAction_->setToolTip(tr("Repeat the last analysis (spectrum or S-parameters) whenever something changes"));
    toolbar->addAction(autoRunAction_);
    rerunTimer_ = new QTimer(this);
    rerunTimer_->setSingleShot(true);
    rerunTimer_->setInterval(300);  // debounce: wait until the user stops editing
    connect(rerunTimer_, &QTimer::timeout, this, [this] {
        if (CellView* v = currentView()) {
            if (v->lastRun == RunKind::Spectrum) doSimulation(false);
            else if (v->lastRun == RunKind::Network) doNetworkAnalysis(false);
        }
    });

    addAction(help, tr("&Documentation (HTML)"), QKeySequence::HelpContents, &MainWindow::openDocumentation, false);
    help->addAction(tr("&About"), this, &MainWindow::about);

    // Delete only acts while the schematic has focus, so it never steals the
    // Delete key from a text field in the property editor.
    auto* del = new QAction(tr("Delete"), this);
    del->setShortcuts({QKeySequence::Delete, QKeySequence(Qt::Key_Backspace)});
    del->setShortcutContext(Qt::WidgetShortcut);
    connect(del, &QAction::triggered, this, [this] {
        if (SchematicScene* scene = currentScene()) scene->deleteSelection();
    });
    view_->addAction(del);
    toolbar->addAction(del);

    // Analyzer settings (apply to every scope).
    toolbar->addSeparator();
    toolbar->addWidget(new QLabel(tr(" FFT size ")));
    fftSizeCombo_ = new QComboBox;
    for (int n = 1024; n <= 262144; n *= 2) fftSizeCombo_->addItem(QString::number(n), n);
    fftSizeCombo_->setCurrentText("8192");
    toolbar->addWidget(fftSizeCombo_);
    connect(fftSizeCombo_, &QComboBox::currentIndexChanged, this, [this] {
        recomputeSpectra();
        updatePlot();
    });

    toolbar->addWidget(new QLabel(tr("  Range ")));
    rangeSpin_ = new QSpinBox;
    rangeSpin_->setRange(30, 250);
    rangeSpin_->setValue(100);
    rangeSpin_->setSuffix(" dB");
    toolbar->addWidget(rangeSpin_);
    connect(rangeSpin_, &QSpinBox::valueChanged, this, [this](int db) {
        for (auto& [name, display] : spectrumDisplays_) display->setDynamicRangeDb(db);
    });
}

/// Lists the example projects embedded in the executable (":/examples").
void MainWindow::populateExamplesMenu() {
    const QDir dir(":/examples");
    for (const QString& name : dir.entryList({"*.rfproj"}, QDir::Files, QDir::Name)) {
        const QString path = dir.filePath(name);
        QFile f(path);
        QString title = name;
        if (f.open(QIODevice::ReadOnly)) title = QJsonDocument::fromJson(f.readAll()).object()["name"].toString(name);
        examplesMenu_->addAction(title, this, [this, path] { loadProjectFile(path, true); });
    }
}

// ---- Cells ------------------------------------------------------------------------

SchematicScene* MainWindow::currentScene() const {
    const int i = cellTabs_->currentIndex();
    return (i >= 0 && i < static_cast<int>(views_.size())) ? views_[static_cast<std::size_t>(i)].scene : nullptr;
}

MainWindow::CellView* MainWindow::currentView() {
    const int i = cellTabs_->currentIndex();
    return (i >= 0 && i < static_cast<int>(views_.size())) ? &views_[static_cast<std::size_t>(i)] : nullptr;
}

void MainWindow::addCellView(Project::Cell& cell, bool select) {
    auto* scene = new SchematicScene(cell, this);
    scene->rebuild();
    // Scenes outside the visible cell cannot be edited, but guard anyway.
    connect(scene, &SchematicScene::blockSelected, this, [this, scene](Block* block) {
        if (scene == currentScene()) properties_->setBlock(block);
    });
    connect(scene, &SchematicScene::circuitEdited, this, [this, scene] {
        if (scene == currentScene()) onCircuitEdited();
    });
    connect(scene, &SchematicScene::titleBlockActivated, this, [this, scene] {
        if (scene == currentScene()) editSheet();
    });
    CellView view;
    view.scene = scene;
    views_.push_back(std::move(view));  // before addTab: the tab's selection handler indexes views_
    const int index = cellTabs_->addTab(cell.name);
    updateSheetNumbers();
    if (select) cellTabs_->setCurrentIndex(index);
}

void MainWindow::updateSheetNumbers() {
    for (std::size_t i = 0; i < views_.size(); ++i) {
        views_[i].scene->setSheetNumber(static_cast<int>(i) + 1, static_cast<int>(views_.size()));
    }
}

void MainWindow::destroyCellViews() {
    properties_->setBlock(nullptr);
    view_->setScene(nullptr);
    clearDisplayMarkers();
    for (auto& [name, display] : spectrumDisplays_) display->setTraces({}, {});
    cascadePanel_->setResults({});
    for (auto& [name, view] : networkDisplays_) view->setSweeps({});
    for (CellView& v : views_) {
        v.scene->disconnect();
        delete v.scene;
    }
    views_.clear();
    const QSignalBlocker blocker(cellTabs_);
    while (cellTabs_->count() > 0) cellTabs_->removeTab(0);
}

/// Creates scenes + tabs for every project cell (used after loading).
void MainWindow::rebuildCellViews(int selectIndex) {
    destroyCellViews();
    {
        const QSignalBlocker blocker(cellTabs_);
        for (int i = 0; i < project_.cellCount(); ++i) addCellView(project_.cell(i), false);
        cellTabs_->setCurrentIndex(selectIndex);
    }
    updateSheetNumbers();
    onCellSelected(selectIndex);
}

void MainWindow::onCellSelected(int index) {
    properties_->setBlock(nullptr);
    clearDisplayMarkers();
    if (index < 0 || index >= static_cast<int>(views_.size())) {
        view_->setScene(nullptr);
        return;
    }
    CellView& v = views_[static_cast<std::size_t>(index)];
    view_->setScene(v.scene);
    logView_->setPlainText(v.log);
    updatePlot();
    updateNetworkDisplays();

    if (v.needsFit) {  // deferred: the view must have its final size first
        v.needsFit = false;
        QTimer::singleShot(0, this, [this, scene = v.scene] {
            if (scene != currentScene()) return;
            const QRectF content = scene->itemsBoundingRect();
            view_->fitArea(content.isEmpty() ? scene->sheetRect() : content.adjusted(-60, -60, 60, 60));
        });
    }
}

void MainWindow::newCell() { addCellView(project_.addCell(), true); }

void MainWindow::duplicateCell() {
    const int i = cellTabs_->currentIndex();
    if (i < 0) return;
    addCellView(project_.duplicateCell(i), true);
}

void MainWindow::renameCell() {
    const int i = cellTabs_->currentIndex();
    if (i < 0) return;
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Rename cell"), tr("Cell name:"), QLineEdit::Normal,
                                               project_.cell(i).name, &ok).trimmed();
    if (!ok) return;
    if (!project_.renameCell(i, name)) {
        QMessageBox::warning(this, tr("Rename cell"), tr("The name is empty or already used by another cell."));
        return;
    }
    cellTabs_->setTabText(i, name);
    views_[static_cast<std::size_t>(i)].scene->update();  // the title block shows the cell name
}

void MainWindow::editSheet() {
    const int i = cellTabs_->currentIndex();
    if (i < 0) return;
    SheetDialog dialog(project_.cell(i).sheet, this);
    if (dialog.exec() != QDialog::Accepted) return;
    project_.cell(i).sheet = dialog.result();
    views_[static_cast<std::size_t>(i)].scene->sheetChanged();
    if (view_->scene() == views_[static_cast<std::size_t>(i)].scene) {
        view_->fitArea(views_[static_cast<std::size_t>(i)].scene->sheetRect().adjusted(-20, -20, 20, 20));
    }
}

void MainWindow::deleteCell() {
    const int i = cellTabs_->currentIndex();
    if (i < 0) return;
    if (project_.cellCount() <= 1) {
        QMessageBox::information(this, tr("Delete cell"), tr("A project needs at least one cell."));
        return;
    }
    if (QMessageBox::question(this, tr("Delete cell"), tr("Delete cell \"%1\" and its schematic?").arg(project_.cell(i).name)) !=
        QMessageBox::Yes) {
        return;
    }
    properties_->setBlock(nullptr);
    view_->setScene(nullptr);
    CellView& v = views_[static_cast<std::size_t>(i)];
    v.scene->disconnect();
    delete v.scene;                     // scene before circuit: its items point into the circuit
    project_.removeCell(i);
    views_.erase(views_.begin() + i);
    updateSheetNumbers();
    cellTabs_->removeTab(i);            // selects a neighbour -> onCellSelected()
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
    computeSpectra(v);
    v.log = v.result.log.join('\n');
}

void MainWindow::runSimulation() { doSimulation(true); }
void MainWindow::runNetworkAnalysis() { doNetworkAnalysis(true); }

/// Time-domain run of the current cell. `interactive` (user pressed Run) also brings the first
/// spectrum display to the front; the automatic re-run leaves the window arrangement alone.
void MainWindow::doSimulation(bool interactive) {
    CellView* v = currentView();
    if (!v || v->scene->circuit().blocks().empty()) return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    simulateCell(*v);
    QApplication::restoreOverrideCursor();
    v->lastRun = RunKind::Spectrum;  // this is what is repeated after the next change

    logView_->setPlainText(v->log);
    updatePlot();
    if (interactive && spectrumDocks_.count("Spectrum 1")) spectrumDocks_["Spectrum 1"]->raise();
    statusBar()->showMessage(interactive ? tr("Simulation finished") : tr("Spectrum updated automatically"), 4000);
}

void MainWindow::doNetworkAnalysis(bool interactive) {
    CellView* v = currentView();
    if (!v) return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    v->network = rf::runNetworkAnalysis(v->scene->circuit());
    QApplication::restoreOverrideCursor();
    v->lastRun = RunKind::Network;

    v->log += (v->log.isEmpty() ? "" : "\n") + QString("--- network analysis ---\n") + v->network.log.join('\n');
    logView_->setPlainText(v->log);
    updateNetworkDisplays();
    if (interactive) {
        // bring the display of the first analyzer to the front
        for (const auto& [name, dock] : networkDocks_) {
            if (name == "Network 1" || networkDisplays_.count(name)) { dock->raise(); break; }
        }
    }
    statusBar()->showMessage(v->network.sweeps.empty() ? tr("No S-parameters: see the Log window")
                                                       : (interactive ? tr("Network analysis finished") : tr("S-parameters updated automatically")), 4000);
}

void MainWindow::recomputeSpectra() {
    if (CellView* v = currentView()) {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        computeSpectra(*v);
        QApplication::restoreOverrideCursor();
    }
}

// ---- Display windows -----------------------------------------------------------------------

/// All bottom docks are tabbed with the first one; the user can drag a tab out into its own window.
void MainWindow::addBottomDock(QDockWidget* dock) {
    if (bottomAnchor_) {
        tabifyDockWidget(bottomAnchor_, dock);
    } else {
        addDockWidget(Qt::BottomDockWidgetArea, dock);
        bottomAnchor_ = dock;
    }
}

/// The spectrum display with this name; created (and docked) on first use.
SpectrumDisplay* MainWindow::spectrumDisplay(const QString& name) {
    const auto it = spectrumDisplays_.find(name);
    if (it != spectrumDisplays_.end()) return it->second;
    auto* display = new SpectrumDisplay;
    display->setDynamicRangeDb(rangeSpin_ ? rangeSpin_->value() : 100);
    auto* dock = new QDockWidget(name, this);
    dock->setObjectName("dock_" + name);
    dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    dock->setWidget(display);
    addBottomDock(dock);
    spectrumDisplays_[name] = display;
    spectrumDocks_[name] = dock;
    return display;
}

SParamView* MainWindow::networkDisplay(const QString& name) {
    const auto it = networkDisplays_.find(name);
    if (it != networkDisplays_.end()) return it->second;
    auto* view = new SParamView;
    auto* dock = new QDockWidget(name, this);
    dock->setObjectName("dock_" + name);
    dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    dock->setWidget(view);
    addBottomDock(dock);
    networkDisplays_[name] = view;
    networkDocks_[name] = dock;
    return view;
}

void MainWindow::clearDisplayMarkers() {
    for (auto& [name, display] : spectrumDisplays_) display->clearMarkers();
}

/// Shows each analyzer's sweep in the display it selected; unused displays (except "Network 1") are removed.
void MainWindow::updateNetworkDisplays() {
    std::map<QString, std::vector<SParamSweep>> groups;
    if (CellView* v = currentView()) {
        for (const SParamSweep& sweep : v->network.sweeps) {
            const Block* analyzer = v->scene->circuit().block(sweep.analyzerId);
            const auto* na = dynamic_cast<const NetworkAnalyzerBlock*>(analyzer);
            groups[na ? na->displayName() : QString("Network 1")].push_back(sweep);
        }
    }
    for (const auto& [name, sweeps] : groups) networkDisplay(name);
    std::vector<QString> unused;
    for (const auto& [name, view] : networkDisplays_) {
        if (!groups.count(name) && name != "Network 1") unused.push_back(name);
    }
    for (const QString& name : unused) {
        QDockWidget* dock = networkDocks_[name];
        removeDockWidget(dock);
        dock->deleteLater();
        networkDocks_.erase(name);
        networkDisplays_.erase(name);
    }
    for (auto& [name, view] : networkDisplays_) view->setSweeps(groups[name]);
}

/// Distributes the scope traces over the spectrum displays the scopes selected, creates displays
/// that are now in use and removes the ones that are not ("Spectrum 1" always stays).
void MainWindow::updatePlot() {
    std::map<QString, QVector<SpectrumPlot::Trace>> traces;
    std::map<QString, QVector<ScopeMeasurement>> measurements;
    std::vector<CascadeResult> cascades;
    if (CellView* v = currentView()) {
        for (const auto& block : v->scene->circuit().blocks()) {
            const auto* scope = dynamic_cast<const ScopeBlock*>(block.get());
            if (!scope || !scope->isShown()) continue;
            const auto cached = v->spectra.find(block->id());
            if (cached == v->spectra.end()) continue;  // new/rewired scope: needs a re-run

            SpectrumPlot::Trace trace{block->id(), block->name(), cached->second, traceColor(block->id()), {}};
            const ChannelPlan plan = scope->channelPlan();
            const QString display = scope->displayName();
            if (plan.enabled) {
                const ChannelMeasurement m = measureChannels(cached->second, plan);
                for (const ChannelResult& c : m.channels) {
                    if (!c.inSpan) continue;
                    trace.bands.append({c.centerHz - c.bandwidthHz / 2.0, c.centerHz + c.bandwidthHz / 2.0,
                                        c.isMain, c.isMain ? QString("CH") : c.label});
                }
                measurements[display].append({block->name(), trace.color, m});
            }
            traces[display].append(trace);
        }
        cascades = analyzeCascades(v->scene->circuit());  // analytical, needs no simulation
    }
    for (const auto& [name, list] : traces) spectrumDisplay(name);
    std::vector<QString> unused;
    for (const auto& [name, display] : spectrumDisplays_) {
        if (!traces.count(name) && name != "Spectrum 1") unused.push_back(name);
    }
    for (const QString& name : unused) {
        QDockWidget* dock = spectrumDocks_[name];
        removeDockWidget(dock);
        dock->deleteLater();
        spectrumDocks_.erase(name);
        spectrumDisplays_.erase(name);
    }
    for (auto& [name, display] : spectrumDisplays_) display->setTraces(traces[name], measurements[name]);
    cascadePanel_->setResults(cascades);
}

// ---- Reacting to edits -------------------------------------------------------------------------

/// Repeats the last analysis of the current cell shortly after a change (debounced by a timer).
void MainWindow::scheduleRerun() {
    CellView* v = currentView();
    if (!v || v->lastRun == RunKind::None) return;
    if (!autoRunAction_->isChecked()) {
        statusBar()->showMessage(tr("Circuit changed - press F5 (spectrum) or F6 (network) to re-run"));
        return;
    }
    rerunTimer_->start();  // restarts the countdown while the user keeps editing
}

void MainWindow::onCircuitEdited() {
    updatePlot();  // removed scopes etc. apply immediately
    updateNetworkDisplays();
    scheduleRerun();
}

void MainWindow::onParameterChanged(const QString& key) {
    if (SchematicScene* scene = currentScene()) scene->refreshBlocks();
    updatePlot();
    if (key == "display") updateNetworkDisplays();
    // These only change how results are shown or measured, not the simulated signals.
    static const QSet<QString> presentationOnly = {"name", "display", "visible", "channelPreset", "channelOffsetMHz", "adjCount",
                                                    "channelBwMHz", "adjSpacingMHz", "adjBwMHz", "channelReference"};
    if (!presentationOnly.contains(key)) scheduleRerun();
}

// ---- Project files --------------------------------------------------------------

void MainWindow::updateTitle() {
    setWindowTitle(QString("RF Spectrum Simulator - %1%2")
                       .arg(project_.name(), currentFile_.isEmpty() ? QString() : " [" + currentFile_ + "]"));
}

void MainWindow::newProject() {
    destroyCellViews();
    project_ = Project();
    project_.addCell("Cell 1");
    currentFile_.clear();
    rebuildCellViews(0);
    updateTitle();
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

    destroyCellViews();  // scenes must go before the circuits they edit
    project_ = std::move(loaded);
    const QJsonObject& s = project_.settings;
    if (s.contains("fftSize")) fftSizeCombo_->setCurrentText(QString::number(s["fftSize"].toInt(8192)));
    if (s.contains("rangeDb")) rangeSpin_->setValue(s["rangeDb"].toInt(100));
    currentFile_ = (!isExample && path.endsWith(".rfproj")) ? path : QString();  // examples and legacy files are saved as new projects
    rebuildCellViews(0);
    updateTitle();
    return true;
}

void MainWindow::openProject() {
    const QString path = QFileDialog::getOpenFileName(this, tr("Open project"), {}, kOpenFilter);
    if (!path.isEmpty()) loadProjectFile(path, false);
}

bool MainWindow::saveProject() { return currentFile_.isEmpty() ? saveProjectAs() : saveTo(currentFile_); }

bool MainWindow::saveProjectAs() {
    QString path = QFileDialog::getSaveFileName(this, tr("Save project"), project_.name() + ".rfproj", kSaveFilter);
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
    project_.settings = QJsonObject{{"fftSize", fftSizeCombo_->currentData().toInt()},
                                    {"rangeDb", rangeSpin_->value()}};
    file.write(QJsonDocument(project_.toJson()).toJson());
    currentFile_ = path;
    updateTitle();
    statusBar()->showMessage(tr("Saved %1").arg(path), 3000);
    return true;
}

// ---- PDF report -------------------------------------------------------------------

bool MainWindow::openProjectFile(const QString& path) { return loadProjectFile(path, path.startsWith(":/")); }

void MainWindow::exportPdf() {
    QString path = QFileDialog::getSaveFileName(this, tr("Export report"), project_.name() + ".pdf", "PDF (*.pdf)");
    if (path.isEmpty()) return;
    if (!path.endsWith(".pdf", Qt::CaseInsensitive)) path += ".pdf";
    QString error;
    if (exportReportTo(path, &error)) statusBar()->showMessage(tr("Report written to %1").arg(path), 6000);
    else QMessageBox::warning(this, tr("Export report"), error);
}

/// Simulates every cell that has scopes (or analyzers) but no results yet, then writes the PDF.
bool MainWindow::exportReportTo(const QString& path, QString* error) {
    QApplication::setOverrideCursor(Qt::WaitCursor);
    std::vector<ReportCellData> data;
    for (int i = 0; i < project_.cellCount(); ++i) {
        CellView& v = views_[static_cast<std::size_t>(i)];
        Circuit& circuit = project_.cell(i).circuit;
        bool hasScope = false, hasAnalyzer = false;
        for (const auto& b : circuit.blocks()) {
            hasScope = hasScope || b->kind() == Block::Kind::Scope;
            hasAnalyzer = hasAnalyzer || b->kind() == Block::Kind::Analyzer;
        }
        if (hasScope && v.spectra.empty()) simulateCell(v);
        if (hasAnalyzer && v.network.sweeps.empty()) v.network = rf::runNetworkAnalysis(circuit);

        ReportCellData d;
        d.cell = &project_.cell(i);
        d.scene = v.scene;
        d.spectra = v.spectra;
        d.network = &v.network;
        d.cascades = analyzeCascades(circuit);
        data.push_back(std::move(d));
    }
    const bool ok = exportPdfReport(path, project_.name(), data, error);
    QApplication::restoreOverrideCursor();
    updatePlot();
    return ok;
}

// ---- Help ----------------------------------------------------------------------------

void MainWindow::openDocumentation() {
    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
#ifdef RFSIM_SOURCE_DIR
        QString(RFSIM_SOURCE_DIR) + "/docs/html/index.html",
#endif
        appDir + "/../docs/html/index.html", appDir + "/docs/html/index.html", appDir + "/../../docs/html/index.html",
        QDir::currentPath() + "/docs/html/index.html"};
    for (const QString& path : candidates) {
        if (QFileInfo::exists(path)) {
            QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absoluteFilePath()));
            return;
        }
    }
    QMessageBox::information(this, tr("Documentation"), tr("The HTML documentation (docs/html/index.html) was not found next to the program."));
}

void MainWindow::about() {
    QMessageBox::about(this, tr("About RF Spectrum Simulator"),
                       tr("<b>RF Spectrum Simulator</b><br>Block-diagram simulation of RF and communication systems: "
                          "spectra, noise, nonlinearity, S-parameters, link budgets.<br><br>"
                          "Press F1 for the documentation, or open an example from File ▸ Open example."));
}

}  // namespace rf
