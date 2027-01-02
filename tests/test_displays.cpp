// Tests of the main window: instrument windows, project tree and circuit cells (no test framework). Runs the real main window with the
// "offscreen" platform and operates the displays through their widgets, as a user would.

#include <cstdio>
#include <set>

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QImage>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTimer>
#include <QTreeWidget>

#include "gui/BlockItem.h"
#include "gui/ExampleBrowser.h"
#include "gui/InstrumentDisplay.h"
#include "gui/MainWindow.h"
#include "gui/MarkdownDialog.h"
#include "gui/NoiseView.h"
#include "gui/ProjectTree.h"
#include "gui/PropertyEditor.h"
#include "gui/Ribbon.h"
#include "gui/SchematicScene.h"
#include "gui/SchematicView.h"
#include "gui/SParamView.h"
#include "gui/SpectrumDisplay.h"
#include "gui/SweepWindow.h"
#include "gui/WireItem.h"

using namespace rf;

static int failures = 0;
static void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

static InstrumentDisplay* find(const QString& name) {
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);  // really remove deleted windows
    for (QWidget* w : QApplication::topLevelWidgets()) {
        if (auto* d = qobject_cast<InstrumentDisplay*>(w); d && d->objectName() == name) return d;
    }
    return nullptr;
}

static void trigger(MainWindow& window, const QString& text) {
    for (QAction* a : window.findChildren<QAction*>()) {
        if (a->text().remove('&').startsWith(text)) return a->trigger();
    }
    check(false, qPrintable("menu entry exists: " + text));
}

static ProjectTree* tree(MainWindow& window) { return window.findChild<ProjectTree*>(); }

static void tick(InstrumentDisplay* d, int row, bool on) {
    d->findChild<QListWidget*>("traceList")->item(row)->setCheckState(on ? Qt::Checked : Qt::Unchecked);
}
static int listed(InstrumentDisplay* d) { return d->findChild<QListWidget*>("traceList")->count(); }
static QDoubleSpinBox* spin(InstrumentDisplay* d, const char* name) { return d->findChild<QDoubleSpinBox*>(name); }

/// A display added with the Displays menu.
static InstrumentDisplay* add(MainWindow& window, const QString& entry, const QString& expectedName) {
    for (QMenu* menu : window.findChildren<QMenu*>()) {
        if (menu->title() == "&Displays") emit menu->aboutToShow();
    }
    trigger(window, entry);
    return find(expectedName);
}

static void testSpectrum() {
    MainWindow window;
    window.show();
    check(!find("Spectrum 1")->isVisible(), "No display is open before a run");
    trigger(window, "Run spectrum");
    InstrumentDisplay* one = find("Spectrum 1");
    check(one->isVisible() && one->isWindow() && one->hasTraces(), "Run opens the spectrum display as a window");
    check(!find("Network 1")->isVisible(), "Run spectrum leaves the network display closed");

    InstrumentDisplay* two = add(window, "New spectrum display", "Spectrum 2");
    check(two && two->isVisible() && !two->hasTraces(), "A new display opens without traces");
    check(listed(two) == listed(one) && listed(two) > 1, "It offers every trace of the cell");
    const auto before = one->plot()->traces().size();
    tick(two, 0, true);
    check(two->plot()->traces().size() == 1 && one->plot()->traces().size() == before, "Ticking a trace affects one display only");

    // Scale
    const double top = one->plot()->yTop(), start = one->plot()->viewStartHz();
    spin(two, "scaleTop")->setValue(-20);
    spin(two, "scaleRange")->setValue(60);
    const double middle = (two->plot()->viewStartHz() + two->plot()->viewStopHz()) / 2e6;
    spin(two, "scaleStart")->setValue(middle);
    check(two->plot()->yTop() == -20 && two->plot()->yRange() == 60 && two->plot()->isZoomed(), "Scale controls change the plot");
    check(!two->findChild<QCheckBox*>("scaleAuto")->isChecked(), "Typing a top level switches Auto Y off");
    check(one->plot()->yTop() == top && one->plot()->viewStartHz() == start, "The other display keeps its scale");
    const double stop = two->plot()->viewStopHz();
    spin(two, "scaleStart")->setValue(1e6);
    check(two->plot()->viewStopHz() == stop, "A range without data is refused");

    // Markers
    two->plot()->addMarker();
    two->plot()->addMarker();
    one->plot()->addMarker();
    check(two->plot()->markerCount() == 2 && one->plot()->markerCount() == 1, "Markers are independent");

    // Run again, change of cell and back
    trigger(window, "Run spectrum");
    check(two->plot()->yTop() == -20 && two->plot()->markerCount() == 2, "Scale and markers survive a run");
    emit tree(window)->duplicateRequested(0);
    check(find("Spectrum 2")->plot()->markerCount() == 2, "A duplicated cell gets the display settings");
    check(!find("Spectrum 1")->isVisible(), "The displays of the other cell are closed");
    find("Spectrum 2")->plot()->clearMarkers();
    emit tree(window)->cellRequested(0);
    two = find("Spectrum 2");
    check(two->isVisible() && two->plot()->markerCount() == 2 && two->plot()->yTop() == -20 && two->plot()->isZoomed() &&
              two->plot()->traces().size() == 1,
          "Returning to a cell restores its displays");

    // Closing
    two->close();
    check(find("Spectrum 2") != nullptr, "A closed display with traces is kept");
    trigger(window, "Run spectrum");
    check(find("Spectrum 2")->isVisible(), "Run opens it again");
    tick(find("Spectrum 2"), 0, false);
    find("Spectrum 2")->close();
    check(find("Spectrum 2") == nullptr, "A closed display without traces is removed");
}

static void testNetwork() {
    MainWindow window;
    window.show();
    check(window.openProjectFile(QString(EXAMPLES_DIR) + "/extra/multiband_lte_repeater.rfproj"), "Repeater example loads");
    emit tree(window)->cellRequested(1);
    trigger(window, "Run network analysis");
    InstrumentDisplay *one = find("Network 1"), *two = find("Network 2");
    check(one && two && one->isVisible() && two->isVisible(), "Each analyzer opens its own display");
    check(one->plot()->traces().size() == 2 && listed(one) == 8, "S11 and S21 are shown, all parameters are offered");
    tick(one, 5, true);
    check(one->plot()->traces().size() == 3 && two->plot()->traces().size() == 2, "Traces of another analyzer can be added");

    auto* mode = two->findChild<QComboBox*>("networkMode");
    spin(two, "scaleTop")->setValue(5);
    mode->setCurrentIndex(1);
    check(two->plot()->yUnit() == "deg" && two->plot()->yScale().automatic, "Phase has its own scale");
    check(one->plot()->yUnit() == "dB", "The other display still shows magnitude");
    const QJsonObject state = two->state();
    mode->setCurrentIndex(0);
    check(two->plot()->yTop() == 5 && !two->plot()->yScale().automatic, "The magnitude scale is remembered");

    SParamView restored;
    restored.setState(state);
    check(restored.state() == state && !state.isEmpty(), "Network display settings round trip");
    restored.setState({});
    check(restored.state().isEmpty(), "An empty state restores the defaults");
}

/// Presses the mouse at one point of the schematic and releases it at another (scene coordinates).
static void drag(MainWindow& window, const QPointF& from, const QPointF& to) {
    auto* view = window.findChild<SchematicView*>();
    auto send = [&](QEvent::Type type, const QPointF& scenePos, Qt::MouseButtons buttons) {
        const QPointF p = view->mapFromScene(scenePos);
        QMouseEvent e(type, p, view->viewport()->mapToGlobal(p), type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, buttons, Qt::NoModifier);
        QCoreApplication::sendEvent(view->viewport(), &e);
    };
    send(QEvent::MouseButtonPress, from, Qt::LeftButton);
    send(QEvent::MouseMove, to, Qt::LeftButton);
    send(QEvent::MouseButtonRelease, to, Qt::NoButton);
}

static QTreeWidgetItem* treeItem(MainWindow& window, const QString& text) {
    const auto items = window.findChild<QTreeWidget*>("projectTree")->findItems(text, Qt::MatchExactly | Qt::MatchRecursive);
    return items.isEmpty() ? nullptr : items.first();
}

static void testCells() {
    MainWindow window;
    window.show();
    auto* view = window.findChild<SchematicView*>();
    auto scene = [&] { return qobject_cast<SchematicScene*>(view->scene()); };
    check(treeItem(window, "Power amplifier") != nullptr, "The tree lists the blocks of a cell");

    emit tree(window)->newCellRequested(CellLevel::Circuit);
    const int circuitCell = 3;  // after the three cells of the first example
    check(scene()->circuit().level() == CellLevel::Circuit && scene()->circuit().blocks().size() == 4, "A new circuit cell opens with its ports and data");
    check(!scene()->addBlock("Amplifier", {}), "System blocks are refused in a circuit cell");
    view->fitArea(scene()->sheetRect());
    // P1 (pin at 240, 300) and P2 (pin at 760, 300) are part of the new cell.
    scene()->addBlock("Resistor", {500, 300});
    Block* shunt = scene()->addBlock("Capacitor", {500, 440});
    scene()->selectBlock(shunt->id());
    trigger(window, "Rotate");
    check(shunt->rotation() == 90, "Rotate turns the selected component");
    drag(window, {240, 300}, {460, 300});
    drag(window, {760, 300}, {540, 300});  // started from the port: any direction works
    check(scene()->circuit().connections().size() == 2, "Pins are wired by dragging");
    drag(window, {500, 400}, {340, 300});
    check(scene()->circuit().connections().size() == 3, "A wire can end on another wire");
    trigger(window, "Run network analysis");
    check(find("Network 1")->isVisible() && find("Network 1")->plot()->traces().size() == 2, "A circuit cell shows its S-parameters");
    check(listed(find("Network 1")) == 4 && !find("Spectrum 1"), "It has no spectrum display");

    // Use it in the system cell.
    emit tree(window)->cellRequested(0);
    emit tree(window)->placeRequested(circuitCell);
    const Block* user = scene()->circuit().blocks().back().get();
    check(user->kind() == Block::Kind::Cell && user->text("cell") == user->name(), "A circuit cell is placed from the tree");
    emit scene()->blockActivated(const_cast<Block*>(user));
    QCoreApplication::processEvents();
    check(scene()->circuit().level() == CellLevel::Circuit, "Double-clicking the block opens its circuit");
    emit tree(window)->duplicateRequested(circuitCell);
    check(scene()->circuit().level() == CellLevel::Circuit && scene()->circuit().connections().size() == 3, "Duplicating keeps the circuit");
    QTreeWidgetItem* resistor = treeItem(window, "Power amplifier");
    emit window.findChild<QTreeWidget*>("projectTree")->itemClicked(resistor, 0);
    check(scene()->circuit().level() == CellLevel::System && scene()->selectedItems().size() == 1, "Clicking a block in the tree selects it in its cell");
}

/// A change in a circuit cell reaches the results of the system cell that uses it.
static void testUpdate() {
    MainWindow window;
    window.show();
    check(window.openProjectFile(QString(EXAMPLES_DIR) + "/10_circuit_level_cells.rfproj"), "Circuit example loads");
    trigger(window, "Run spectrum");
    auto peak = [&] {
        const auto traces = find("Spectrum 1")->plot()->traces();
        const auto& power = traces.last().spectrum.powerDbm;
        return *std::max_element(power.begin(), power.end());
    };
    const double before = peak();
    emit window.findChild<QTreeWidget*>("projectTree")->itemClicked(treeItem(window, "gm"), 0);
    auto* editor = window.findChild<PropertyEditor*>();
    check(editor->block() && editor->block()->name() == "gm", "A component is edited from the tree");
    editor->findChild<QDoubleSpinBox*>()->setValue(20);
    emit tree(window)->cellRequested(0);
    QEventLoop loop;  // the re-run starts 0.3 s later
    QTimer::singleShot(600, &loop, &QEventLoop::quit);
    loop.exec();
    check(peak() < before - 3, "The system cell is simulated again when its circuit changed");
}

/// Ink of a colour close to `color` in the picture of a graph's plot, as a fraction of its pixels.
static double inkOf(const QImage& image, const QColor& color) {
    int count = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor c = image.pixelColor(x, y);
            count += std::abs(c.red() - color.red()) + std::abs(c.green() - color.green()) + std::abs(c.blue() - color.blue()) < 60;
        }
    }
    return double(count) / (image.width() * image.height());
}
static QImage picture(QGraphicsScene* scene, const QRectF& area) {
    QImage image(area.size().toSize(), QImage::Format_RGB32);
    image.fill(Qt::white);
    QPainter p(&image);
    scene->render(&p, QRectF(), area);
    return image;
}

static void testNoiseFigure() {
    MainWindow window;
    window.show();
    check(window.openProjectFile(QString(EXAMPLES_DIR) + "/02_5g_nr_n78_receiver_frontend.rfproj"), "Receiver example loads");
    check(!find("Noise 1"), "No noise display without a noise figure analyzer");
    emit tree(window)->cellRequested(2);
    trigger(window, "Run network analysis");
    InstrumentDisplay* noise = find("Noise 1");
    check(noise && noise->isVisible() && !find("Network 1")->isVisible(), "The noise figure analyzer opens its display");
    check(noise->plot()->traces().size() == 2 && listed(noise) == 2 && noise->plot()->yUnit() == "dB", "Noise figure and gain are shown");
    auto* mode = noise->findChild<QComboBox*>("noiseMode");
    mode->setCurrentIndex(1);
    check(noise->plot()->traces().size() == 1 && noise->plot()->yUnit() == "K", "The noise temperature is shown in kelvin");
    const QJsonObject state = noise->state();
    NoiseView restored;
    restored.setState(state);
    check(restored.state() == state && !state.isEmpty(), "Noise display settings round trip");
    mode->setCurrentIndex(0);

    auto* view = window.findChild<SchematicView*>();
    auto* scene = qobject_cast<SchematicScene*>(view->scene());
    emit window.findChild<Ribbon*>()->graphRequested("Noise");
    check(scene->cell().graphs.size() == 1 && inkOf(picture(scene, scene->cell().graphs.begin()->second.rect), QColor("#d62728")) > 1e-3,
          "Its graph is drawn on the sheet");
    QTemporaryDir folder;
    QString error;
    check(window.exportPdfTo(folder.filePath("sheets.pdf"), &error), "The sheets are printed");
}

/// The simulated bandwidth in the toolbar belongs to the open cell.
static void testBandwidth() {
    MainWindow window;
    window.show();
    auto* box = window.findChild<QDoubleSpinBox*>("simulatedBandwidth");
    auto cell = [&]() -> const Circuit& { return qobject_cast<SchematicScene*>(window.findChild<SchematicView*>()->scene())->circuit(); };
    check(box && box->value() == 0.0 && box->text() == "Automatic", "The bandwidth is automatic by default");
    box->setValue(600.0);
    check(cell().simulatedBandwidthHz() == 600e6, "The toolbar sets the bandwidth of the schematic");
    check(window.openProjectFile(":/examples/02_5g_nr_n78_receiver_frontend.rfproj") && box->value() == 0.0 && cell().simulatedBandwidthHz() == 0.0,
          "Another schematic has its own bandwidth");
}

/// The intercept point meter writes its values on the block, and removes them when they are no longer valid.
static void testInterceptMeter() {
    MainWindow window;
    window.show();
    auto* scene = qobject_cast<SchematicScene*>(window.findChild<SchematicView*>()->scene());
    for (QGraphicsItem* item : scene->items()) item->setSelected(true);
    scene->deleteSelection();
    Block* meter = scene->addBlock("Intercept Point Meter", {100, 100});
    Block* amplifier = scene->addBlock("Amplifier", {400, 100});
    const int from = meter->id(), to = amplifier->id();
    scene->joinPins({from, true, 0}, {to, false, 0});
    scene->joinPins({to, true, 0}, {from, false, 0});
    check(scene->circuit().connections().size() == 2 && meter->summary().contains("Press F6"), "The meter is wired and has no values yet");
    trigger(window, "Run network analysis");
    check(meter->summary().contains("OIP3 31.0") && meter->summary().contains("OIP2 55.0"), "F6 writes OIP2 and OIP3 on the block");
    InstrumentDisplay* graph = find("Intercept 1");
    check(graph && graph->isVisible() && listed(graph) == 4, "The meter opens its display: the tone and IM2, IM3, IM5");
    bool oip3 = false;
    for (const SpectrumPlot::Trace& t : graph->plot()->traces()) for (const auto& c : t.callouts) oip3 = oip3 || (c.text == "OIP3 31.0 dBm" && std::abs(c.x / 1e6 - 11.0) < 0.05);
    check(oip3, "OIP3 is marked where the lines cross, at the input power IIP3");
    emit window.findChild<Ribbon*>()->graphRequested("Intercept");
    check(scene->cell().graphs.size() == 1 && inkOf(picture(scene, scene->cell().graphs.begin()->second.rect), QColor("#d62728")) > 1e-3, "Its graph is drawn on the sheet");
    trigger(window, "Auto re-run");  // off
    scene->addBlock("Attenuator", {700, 100});
    check(meter->summary().contains("Press F6"), "Without automatic runs a change clears the values");
    check(!find("Intercept 1")->hasTraces(), "... also in the display");
}

/// Undo, redo, copy and paste, and the question about unsaved changes.
static void testHistory() {
    MainWindow window;
    window.show();
    auto scene = [&] { return qobject_cast<SchematicScene*>(window.findChild<SchematicView*>()->scene()); };
    auto blocks = [&] { return scene()->circuit().blocks().size(); };
    auto wires = [&] { return scene()->circuit().connections().size(); };
    const std::size_t blocks0 = blocks(), wires0 = wires();
    check(!window.hasUnsavedChanges() && !window.isWindowModified(), "An opened project has no changes");

    trigger(window, "Select all");
    trigger(window, "Delete");
    check(blocks() == 0 && window.hasUnsavedChanges() && window.isWindowModified(), "Deleting is a change");
    trigger(window, "Undo");
    check(blocks() == blocks0 && wires() == wires0 && !window.hasUnsavedChanges(), "Undo brings everything back, and there is nothing to save");
    trigger(window, "Redo");
    check(blocks() == 0, "Redo");
    trigger(window, "Undo");
    trigger(window, "Undo");
    check(blocks() == blocks0, "Undo stops at the opened project");

    // A parameter, with a result on display.
    trigger(window, "Run spectrum");
    const Block* amplifier = nullptr;
    auto findAmplifier = [&] {
        for (const auto& b : scene()->circuit().blocks()) if (b->kind() == Block::Kind::Amplifier) amplifier = b.get();
    };
    findAmplifier();
    scene()->selectBlock(amplifier->id());
    auto* editor = window.findChild<PropertyEditor*>();
    editor->findChild<QDoubleSpinBox*>()->setValue(7.0);  // the gain is the first number
    check(amplifier->number("gainDb") == 7.0, "The gain is edited");
    const int id = amplifier->id();
    trigger(window, "Undo");
    findAmplifier();
    check(amplifier->id() == id && amplifier->number("gainDb") == 20.0 && editor->block() == amplifier, "Undo restores a parameter and keeps the selection");
    check(!find("Spectrum 1")->plot()->traces().isEmpty(), "The display keeps its traces");

    // Copy and paste.
    trigger(window, "Select all");
    trigger(window, "Copy");
    trigger(window, "Paste");
    check(blocks() == 2 * blocks0 && wires() == 2 * wires0, "Blocks are pasted with the wires between them");
    std::set<QString> names;
    std::set<std::pair<double, double>> places;
    for (const auto& b : scene()->circuit().blocks()) {
        names.insert(b->name());
        places.insert({b->position().x(), b->position().y()});
    }
    check(names.size() == blocks() && places.size() == blocks(), "Copies have names and places of their own");
    trigger(window, "Undo");
    check(blocks() == blocks0, "Pasting is undone in one step");
    emit tree(window)->newCellRequested(CellLevel::Circuit);
    const std::size_t components = blocks();
    trigger(window, "Paste");
    check(blocks() == components, "System blocks are not pasted in a circuit cell");
    trigger(window, "Undo");
    check(scene()->circuit().level() == CellLevel::System, "Undo removes a new cell");

    // The question when closing.
    auto answer = [](QMessageBox::StandardButton button) {
        QTimer::singleShot(0, [button] {
            if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) box->button(button)->click();
        });
    };
    check(!window.hasUnsavedChanges(), "Everything is undone");
    scene()->addBlock("Amplifier", {300, 300});
    answer(QMessageBox::Cancel);
    check(!window.close() && window.isVisible(), "Cancel keeps the window open");
    answer(QMessageBox::Discard);
    check(window.close(), "Discard closes it");
}

/// EVM in the channel table and as a constellation, and the sweep window.
static void testEvmAndSweep() {
    MainWindow window;
    window.show();
    auto* scene = qobject_cast<SchematicScene*>(window.findChild<SchematicView*>()->scene());
    Block *scope = nullptr, *source = nullptr;
    for (const auto& b : scene->circuit().blocks()) {
        if (b->kind() == Block::Kind::Scope) b->setParameter("evm", "Off");
        if (b->name() == "Scope: PA out") scope = b.get();
        if (b->kind() == Block::Kind::Source) source = b.get();
    }
    scope->setParameter("evm", "On");
    trigger(window, "Run spectrum");
    auto* spectrum = qobject_cast<SpectrumDisplay*>(find("Spectrum 1"));
    auto* mode = spectrum->findChild<QComboBox*>("spectrumMode");
    auto* constellation = spectrum->findChild<ConstellationPlot*>();
    check(constellation->clouds().size() == 1 && constellation->clouds().first().label.contains("EVM"), "The constellation of the scope is there");
    check(spectrum->visiblePlot() == spectrum->plot(), "The display starts with the spectrum");
    mode->setCurrentIndex(1);
    check(spectrum->visiblePlot() == constellation && spectrum->state()["mode"].toInt() == 1, "The constellation replaces it, and this is saved");

    trigger(window, "Parameter sweep");
    SweepWindow* sweep = nullptr;
    for (QWidget* w : QApplication::topLevelWidgets()) if (auto* s = qobject_cast<SweepWindow*>(w)) sweep = s;
    auto* block = sweep->findChild<QComboBox*>("sweepBlock");
    auto* parameter = sweep->findChild<QComboBox*>("sweepParameter");
    block->setCurrentIndex(block->findData(source->id()));
    emit block->activated(block->currentIndex());
    parameter->setCurrentIndex(parameter->findData("powerDbm"));
    emit parameter->activated(parameter->currentIndex());
    check(sweep->findChild<QDoubleSpinBox*>("sweepStart")->value() == -20.0 && sweep->findChild<QDoubleSpinBox*>("sweepStop")->value() == 0.0, "A range around the value is suggested");
    sweep->findChild<QSpinBox*>("sweepPoints")->setValue(3);
    auto* quantity = sweep->findChild<QComboBox*>("sweepQuantity");
    quantity->setCurrentIndex(quantity->findData("channel"));
    sweep->run();
    check(sweep->plot()->traces().size() == 3, "The channel power of every scope is drawn");
    quantity->setCurrentIndex(quantity->findData("evm"));
    check(sweep->plot()->traces().size() == 1 && sweep->plot()->yUnit() == "%", "... and the EVM of the one that measures it");
    check(scene->cell().sweep["parameter"].toString() == "powerDbm" && window.hasUnsavedChanges(), "The set-up belongs to the project");
    emit tree(window)->newCellRequested(CellLevel::System);
    check(sweep->plot()->traces().isEmpty(), "Another cell has its own sweep");
}

/// The PDF has the sheets and nothing else: one page per cell, in the paper size of its sheet.
static void testPdf() {
    QTemporaryDir folder;
    const QString project = folder.filePath("sheets.rfproj"), pdf = folder.filePath("sheets.pdf");
    QFile example(":/examples/01_lte_transmitter_linearity.rfproj");
    check(example.open(QIODevice::ReadOnly), "The example opens");
    QJsonObject root = QJsonDocument::fromJson(example.readAll()).object();
    QJsonObject cell = root["cells"].toArray().first().toObject();
    QJsonArray cells;
    for (const char* size : {"A4", "A3", "A1"}) {
        QJsonObject sheet = cell["sheet"].toObject();
        sheet["size"] = size;
        cell["sheet"] = sheet;
        cell["name"] = QString("Cell ") + size;
        cells.append(cell);
    }
    root["cells"] = cells;
    QFile file(project);
    check(file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(root).toJson()) > 0, "A project with three cells is written");
    file.close();

    MainWindow window;
    QString error;
    check(window.openProjectFile(project) && window.exportPdfTo(pdf, &error), "Its sheets are printed");
    QFile result(pdf);
    check(result.open(QIODevice::ReadOnly), "The PDF opens");
    const QByteArray bytes = result.readAll();
    QList<int> widths;  // of the pages, in points
    for (qsizetype at = bytes.indexOf("/MediaBox ["); at >= 0; at = bytes.indexOf("/MediaBox [", at + 1)) {
        widths.append(qRound(bytes.mid(at + 11, 40).simplified().split(' ').value(2).toDouble()));
    }
    check(widths == QList<int>({842, 1191, 2384}), "One page per cell, as large as its sheet");
    check(!window.exportPdfTo(folder.filePath("missing/sheets.pdf"), &error) && !error.isEmpty(), "A file that cannot be written is reported");
}

/// Each port of the network analyzer is wired by dragging to an input or to an output.
static void testAnalyzerPorts() {
    MainWindow window;
    window.show();
    auto* scene = qobject_cast<SchematicScene*>(window.findChild<SchematicView*>()->scene());
    window.findChild<SchematicView*>()->fitArea(scene->sheetRect());
    for (QGraphicsItem* item : scene->items()) item->setSelected(true);  // the window starts with an example
    scene->deleteSelection();
    const qreal w = BlockItem::kWidth, h = BlockItem::kHeight / 2;
    const QPointF amp(600, 200), vna(600, 400);
    scene->addBlock("Amplifier", amp);
    scene->addBlock("Network Analyzer", vna);
    drag(window, vna + QPointF(w, h), amp + QPointF(w, h));  // port 1 to the output
    drag(window, amp + QPointF(0, h), vna + QPointF(0, h));  // the input to port 2
    check(scene->circuit().connections().size() == 2, "Analyzer ports are wired to the ports of their own side");
    for (QGraphicsItem* item : scene->items()) {
        auto* wire = qgraphicsitem_cast<WireItem*>(item);
        if (!wire) continue;
        const QRectF r = wire->path().boundingRect();
        check(wire->from()->isOutput() ? r.left() >= amp.x() + w && r.right() > amp.x() + w + 5 : r.right() <= amp.x() && r.left() < amp.x() - 5,
              "The wire stays outside the blocks");
        check(QPointF(wire->path().elementAt(0)) == wire->from()->scenePos() && wire->path().currentPosition() == wire->to()->scenePos(), "... from port to port");
    }
}

/// The wires of both levels are made of horizontal and vertical pieces, from port to port.
static void testWires() {
    auto isStraight = [](const WireItem* wire) {
        const QPainterPath path = wire->path();
        for (int i = 1; i < path.elementCount(); ++i) {
            const QPointF step = QPointF(path.elementAt(i)) - QPointF(path.elementAt(i - 1));
            if (!path.elementAt(i).isLineTo() || (std::abs(step.x()) > 1e-6 && std::abs(step.y()) > 1e-6)) return false;
        }
        return true;
    };
    int count = 0;
    bool straight = true, joined = true;
    for (const QString& name : QDir(EXAMPLES_DIR).entryList({"*.rfproj"})) {
        QFile file(QString(EXAMPLES_DIR) + "/" + name);
        Project project;
        QString error;
        check(file.open(QIODevice::ReadOnly) && project.fromJson(QJsonDocument::fromJson(file.readAll()).object(), &error), "Example loads");
        for (int i = 0; i < project.cellCount(); ++i) {
            SchematicScene scene(project.cell(i));
            scene.rebuild();
            for (QGraphicsItem* item : scene.items()) {
                auto* wire = qgraphicsitem_cast<WireItem*>(item);
                if (!wire) continue;
                ++count;
                straight = straight && isStraight(wire);
                const QPointF a = wire->path().elementAt(0), b = wire->path().currentPosition();
                joined = joined && a == wire->from()->scenePos() && b == wire->to()->scenePos();
            }
        }
    }
    check(count > 100 && straight, "Wires are horizontal and vertical lines");
    check(joined, "They go from port to port");

    Project project;  // an output to the right of its input, in the same row: the wire goes around the blocks
    project.addCell("Loop");
    Circuit& circuit = project.cell(0).circuit;
    Block* left = circuit.addBlock("Amplifier", QPointF(200, 200));
    Block* right = circuit.addBlock("Amplifier", QPointF(600, 200));
    circuit.connect(right->id(), left->id());
    SchematicScene scene(project.cell(0));
    scene.rebuild();
    for (QGraphicsItem* item : scene.items()) {
        auto* wire = qgraphicsitem_cast<WireItem*>(item);
        if (!wire) continue;
        check(isStraight(wire) && wire->path().boundingRect().bottom() > 200 + BlockItem::kHeight, "A wire back goes below the blocks");
        for (QGraphicsItem* other : scene.items()) {
            if (auto* block = qgraphicsitem_cast<BlockItem*>(other)) block->setPos(block->pos() + QPointF(0, block->pos().x() < 400 ? 200 : 0));
        }
        check(isStraight(wire) && wire->path().currentPosition() == wire->to()->scenePos(), "It follows a block that moves");
    }
}

static void testGraphs() {
    MainWindow window;
    window.show();
    auto* view = window.findChild<SchematicView*>();
    auto scene = [&] { return qobject_cast<SchematicScene*>(view->scene()); };
    auto graphs = [&]() -> std::map<int, Project::Graph>& { return scene()->cell().graphs; };
    const QColor s21("#d62728");

    emit window.findChild<Ribbon*>()->graphRequested("Spectrum");
    check(graphs().size() == 1 && graphs().at(1).display == "Spectrum 1", "A graph is placed from the ribbon");
    const QRectF place = graphs().at(1).rect;
    check(scene()->frameRect().contains(place), "It lies on the sheet");
    const QImage empty = picture(scene(), place);
    trigger(window, "Run spectrum");
    check(!find("Spectrum 1")->isVisible(), "A display that is on the sheet does not open its window");
    const QImage first = picture(scene(), place);
    check(first != empty, "The graph shows the result of a run");
    spin(find("Spectrum 1"), "scaleTop")->setValue(60);
    check(picture(scene(), place) != first, "It follows the scale of its display");
    find("Spectrum 1")->plot()->addMarker();

    view->fitArea(scene()->sheetRect());
    scene()->clearSelection();
    drag(window, place.center(), place.center() + QPointF(100, 40));
    const QRectF moved = graphs().at(1).rect;
    check(moved.size() == place.size() && moved.x() > place.x() + 60, "A graph is moved with the mouse");
    drag(window, moved.bottomRight() - QPointF(5, 5), moved.bottomRight() + QPointF(75, 55));
    check(graphs().at(1).rect.topLeft() == moved.topLeft() && graphs().at(1).rect.width() > moved.width() + 40, "... and resized by its corner");
    emit scene()->graphActivated("Spectrum 1");
    check(find("Spectrum 1")->isVisible(), "Double-clicking it opens the display");

    auto rename = [&](const QString& name) {  // double click on the name above the plot, then the dialog
        QString shown;
        QTimer::singleShot(0, [&] {
            auto* dialog = qobject_cast<QInputDialog*>(QApplication::activeModalWidget());
            if (!dialog) return;
            shown = dialog->textValue();
            dialog->setTextValue(name);
            dialog->accept();
        });
        const QPointF p = view->mapFromScene(graphs().at(1).rect.topLeft() + QPointF(60, 10));
        QMouseEvent e(QEvent::MouseButtonDblClick, p, view->viewport()->mapToGlobal(p), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(view->viewport(), &e);
        return shown;
    };
    const QImage unnamed = picture(scene(), graphs().at(1).rect);
    check(rename("PA output") == "Spectrum 1" && graphs().at(1).title() == "PA output", "Double-clicking its name renames a graph");
    check(picture(scene(), graphs().at(1).rect) != unnamed && graphs().at(1).display == "Spectrum 1", "The new name is drawn; the display is the same");
    Project saved;
    saved.addCell("Copy").graphs = graphs();
    Project loaded;
    QString error;
    check(loaded.fromJson(saved.toJson(), &error) && loaded.cell(0).graphs.begin()->second.name == "PA output", "The name is saved with the project");
    check(rename(" ") == "PA output" && picture(scene(), graphs().at(1).rect) == unnamed, "An empty name restores that of the display");

    emit find("Spectrum 1")->placeRequested();
    check(graphs().size() == 2, "A graph is placed from the display window");
    scene()->setGraphDisplay(2, "Spectrum 3");
    check(find("Spectrum 3") != nullptr, "A graph creates the display it needs");
    scene()->deleteSelection();
    check(graphs().size() == 1 && !find("Spectrum 3"), "Deleting the graph removes it");

    // Graphs of a cell that is not open are drawn with its own results (as in the PDF).
    check(window.openProjectFile(QString(EXAMPLES_DIR) + "/10_circuit_level_cells.rfproj"), "Example with graphs loads");
    emit tree(window)->cellRequested(2);
    SchematicScene* filter = scene();
    const QRectF area = graphs().begin()->second.rect;
    trigger(window, "Run network analysis");
    check(inkOf(picture(filter, area), s21) > 1e-3, "S21 is drawn on the sheet of a custom block");
    find("Network 1")->findChild<QComboBox*>("networkMode")->setCurrentIndex(2);
    check(inkOf(picture(filter, area), s21) < 1e-3, "The graph changes to a Smith chart with its display");
    find("Network 1")->findChild<QComboBox*>("networkMode")->setCurrentIndex(0);
    const QImage open = picture(filter, area);
    emit tree(window)->cellRequested(0);
    check(picture(filter, area) == open, "A graph of another cell looks the same");
}

/// Runs `use` on the markdown editor that `open` shows (it is modal, so `open` returns when it is closed).
template <typename Open, typename Use>
static void withEditor(Open open, Use use) {
    bool shown = false;
    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<MarkdownDialog*>(QApplication::activeModalWidget());
        shown = dialog != nullptr;
        if (dialog) use(*dialog, *dialog->findChild<QPlainTextEdit*>("markdownSource"));
    });
    open();
    check(shown, "The text editor opens");
}

static void selectText(QPlainTextEdit& source, int start, int length) {
    QTextCursor c = source.textCursor();
    c.setPosition(start);
    c.setPosition(start + length, QTextCursor::KeepAnchor);
    source.setTextCursor(c);
}

static void testEditor() {
    MarkdownDialog dialog("gain");
    auto& source = *dialog.findChild<QPlainTextEdit*>("markdownSource");
    auto press = [&](const QString& name) {
        for (QAction* a : dialog.findChildren<QAction*>()) {
            if (a->text() == name) return a->trigger();
        }
        check(false, "Formatting button exists");
    };
    selectText(source, 0, 4);
    press("B");
    check(dialog.markdown() == "**gain**", "Bold marks the selection");
    press("I");
    check(dialog.markdown() == "***gain***", "Italic is added to bold");
    press("B");
    check(dialog.markdown() == "*gain*", "Bold is removed, italic stays");
    press("I");
    check(dialog.markdown() == "gain", "Italic is removed");
    source.setPlainText("one\ntwo");
    source.selectAll();
    press("1. List");
    check(dialog.markdown() == "1. one\n2. two", "Lines are numbered");
    source.selectAll();
    press("1. List");
    check(dialog.markdown() == "one\ntwo", "Numbers are removed");
    press("Table");
    auto* preview = dialog.findChild<QTextBrowser*>("markdownPreview");
    check(preview->toPlainText().contains("Gain") && !preview->toPlainText().contains("|"), "The preview shows a table");
    source.setPlainText("  ");
    check(!dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->isEnabled(), "An empty text is not accepted");
    source.setPlainText("<b>x</b> ![p](file:///etc/hostname)");
    check(preview->toPlainText().contains("<b>"), "HTML is plain text");
}

static void testNotes() {
    QTemporaryDir dir;
    const QString path = dir.filePath("notes.rfproj");
    QImage photo(1600, 800, QImage::Format_RGB32);
    photo.fill(QColor("#aa3377"));
    QRectF textRect, imageRect;
    {
        MainWindow window;
        window.show();
        auto* view = window.findChild<SchematicView*>();
        auto scene = [&] { return qobject_cast<SchematicScene*>(view->scene()); };
        auto notes = [&]() -> std::map<int, Project::Note>& { return scene()->cell().notes; };
        view->fitArea(scene()->sheetRect());

        withEditor([&] { emit window.findChild<Ribbon*>()->textRequested(); }, [](MarkdownDialog& d, QPlainTextEdit&) { d.reject(); });
        check(notes().empty(), "Cancel adds nothing");
        withEditor([&] { emit window.findChild<Ribbon*>()->textRequested(); }, [](MarkdownDialog& d, QPlainTextEdit& source) {
            source.setPlainText("# Link budget");
            d.accept();
        });
        check(notes().size() == 1 && scene()->frameRect().contains(notes().at(1).rect), "A text block is placed from the ribbon");
        const double height = notes().at(1).rect.height();
        withEditor([&] { emit scene()->textActivated(1); }, [](MarkdownDialog& d, QPlainTextEdit& source) {
            check(source.toPlainText() == "# Link budget", "The editor shows its text");
            source.setPlainText("# Link budget\n\nThe noise figure of the receiver limits the range of the link, not the transmitter.");
            d.accept();
        });
        check(notes().at(1).rect.height() > height, "The block grows with its text");
        const QRectF wide = notes().at(1).rect;
        scene()->clearSelection();
        drag(window, wide.center(), wide.center());  // select it
        drag(window, wide.bottomRight() - QPointF(5, 5), wide.bottomRight() - QPointF(165, 5));
        check(notes().at(1).rect.width() < wide.width() - 100 && notes().at(1).rect.height() > wide.height(), "A narrower block is higher");

        QApplication::clipboard()->setText("no image");
        trigger(window, "Paste");
        check(notes().size() == 1, "Pasting text adds no image");
        QApplication::clipboard()->setImage(photo);
        emit window.findChild<Ribbon*>()->imageRequested();
        check(notes().size() == 2 && notes().at(2).isImage(), "An image is pasted");
        imageRect = notes().at(2).rect;
        check(scene()->frameRect().contains(imageRect) && std::abs(imageRect.width() - 2 * imageRect.height()) < 1, "It fits the sheet and keeps its proportions");
        check(inkOf(picture(scene(), imageRect), QColor("#aa3377")) > 0.5, "It is drawn");
        drag(window, imageRect.bottomRight() - QPointF(5, 5), imageRect.bottomRight() - QPointF(205, 5));
        const QRectF smaller = notes().at(2).rect;
        check(smaller.width() < imageRect.width() - 100 && std::abs(smaller.width() - 2 * smaller.height()) < 1, "Resizing keeps the proportions");
        trigger(window, "Paste");
        check(notes().size() == 3 && notes().at(3).rect.topLeft() != notes().at(2).rect.topLeft(), "A second image does not hide the first");
        scene()->deleteSelection();
        check(notes().size() == 2, "Delete removes the selected image");

        photo.save(dir.filePath("photo.jpg"));
        auto* files = new QMimeData;
        files->setUrls({QUrl::fromLocalFile(dir.filePath("photo.jpg"))});
        QApplication::clipboard()->setMimeData(files);
        trigger(window, "Paste");
        QFile jpeg(dir.filePath("photo.jpg"));
        check(jpeg.open(QIODevice::ReadOnly) && notes().size() == 3 && notes().rbegin()->second.image == jpeg.readAll(), "A copied image file is pasted unchanged");
        scene()->deleteSelection();

        emit tree(window)->duplicateRequested(0);
        check(notes().size() == 2, "Duplicating a cell copies its texts and images");
        emit tree(window)->cellRequested(0);
        textRect = notes().at(1).rect;
        imageRect = notes().at(2).rect;
        QFile file(path);  // without the file dialog of an example
        check(file.open(QIODevice::WriteOnly), "Project file opens");
        Project project;
        project.addCell("Notes").notes = notes();
        file.write(QJsonDocument(project.toJson()).toJson());
    }
    MainWindow window;
    window.show();
    check(window.openProjectFile(path), "The project loads again");
    auto* scene = qobject_cast<SchematicScene*>(window.findChild<SchematicView*>()->scene());
    check(scene->cell().notes.at(1).rect == textRect && scene->cell().notes.at(2).rect == imageRect, "Texts and images are in their places");
    check(inkOf(picture(scene, imageRect), QColor("#aa3377")) > 0.5, "The image is inside the project file");
}

/// Destinations of the links of the shown page that start with `prefix`.
static QStringList links(const QTextBrowser* pages, const QString& prefix) {
    QStringList found;
    for (QTextBlock block = pages->document()->begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QString href = it.fragment().charFormat().anchorHref();
            if (href.startsWith(prefix) && !found.contains(href)) found << href;
        }
    }
    return found;
}

/// Every embedded example is on the index page of the Examples window, has a page that explains it, and opens from there.
static void testExamples() {
    MainWindow window;
    window.show();
    for (QMenu* menu : window.findChildren<QMenu*>()) {
        if (menu->title().remove('&') != "File") continue;
        for (QAction* a : menu->actions()) check(!a->text().contains("xample"), "The File menu has no examples");
    }
    trigger(window, "Examples");
    ExampleBrowser* browser = nullptr;
    for (QWidget* w : QApplication::topLevelWidgets()) {
        if (auto* b = qobject_cast<ExampleBrowser*>(w)) browser = b;
    }
    check(browser && browser->isVisible(), "The Examples command opens a window");
    if (!browser) return;
    QTextBrowser* pages = browser->pages();
    QStringList embedded;
    for (const QString& file : QDir(":/examples").entryList({"*.rfproj"}, QDir::Files, QDir::Name)) embedded << "open:" + file.chopped(7);
    QStringList listed = links(pages, "open:");
    listed.sort();
    check(!embedded.isEmpty() && listed == embedded, "Every embedded example is listed");

    const QUrl index = pages->source();
    for (const QString& open : std::as_const(embedded)) {
        const QString name = open.mid(5);
        emit pages->anchorClicked(index.resolved(QUrl(name + ".html")));
        check(pages->documentTitle().startsWith(name.left(2)), qPrintable("Page exists: " + name));
        const QStringList cellLinks = links(pages, open + "#");
        bool drawn = true;
        for (int i = 0; i < cellLinks.size(); ++i) {
            const QUrl picture(QString("schematic:%1/%2").arg(name).arg(i));
            drawn = drawn && !pages->document()->resource(QTextDocument::ImageResource, picture).value<QImage>().isNull();
        }
        Project project;
        QFile file(":/examples/" + name + ".rfproj");
        QString error;
        const bool loaded = file.open(QIODevice::ReadOnly) && project.fromJson(QJsonDocument::fromJson(file.readAll()).object(), &error);
        check(loaded && cellLinks.size() == project.cellCount() && drawn, "... with a picture of every cell");
        for (const QString& manual : links(pages, "manual:")) {
            check(QFile::exists(QString(EXAMPLES_DIR) + "/../docs/html/" + manual.mid(7)), "... and links to pages that exist");
        }
    }
    emit pages->anchorClicked(QUrl(embedded[8] + "#1"));
    check(window.windowTitle().contains("Image frequency"), "An example opens from its page");
    check(qobject_cast<SchematicScene*>(window.findChild<SchematicView*>()->scene())->cell().name == "With image filter", "... at the cell of the clicked schematic");
    check(browser->isVisible(), "The explanation stays open");
}

static void testSave() {
    QTemporaryDir dir;
    const QString path = dir.filePath("test.rfproj");
    QFile::copy(QString(EXAMPLES_DIR) + "/extra/multiband_lte_repeater.rfproj", path);
    QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner);
    {
        MainWindow window;
        window.openProjectFile(path);
        add(window, "New spectrum display", "Spectrum 4");
        spin(find("Spectrum 1"), "scaleTop")->setValue(-33);
        trigger(window, "Save project");
    }
    MainWindow window;
    window.openProjectFile(path);
    check(find("Spectrum 4") != nullptr, "Added displays are saved with the project");
    check(find("Spectrum 1")->plot()->yTop() == -33, "Display settings are saved with the project");
    check(find("Spectrum 2")->plot()->yRange() == 120, "The project's default range applies to the other displays");
}

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    std::setvbuf(stdout, nullptr, _IONBF, 0);  // keep the output if a test crashes (MSVC rejects _IOLBF without a size)
    testSpectrum();
    testNetwork();
    testNoiseFigure();
    testInterceptMeter();
    testHistory();
    testEvmAndSweep();
    testPdf();
    testBandwidth();
    testCells();
    testUpdate();
    testWires();
    testAnalyzerPorts();
    testGraphs();
    testEditor();
    testNotes();
    testExamples();
    testSave();

    {  // closing the main window ends the program although a display and the examples are open
        MainWindow window;
        window.show();
        trigger(window, "Run spectrum");
        trigger(window, "Examples");
        QTimer::singleShot(0, &window, &QWidget::close);
        QTimer::singleShot(5000, &window, [] { QCoreApplication::exit(1); });
        check(QApplication::exec() == 0, "Closing the main window ends the program");
    }
    std::printf(failures ? "\n%d FAILED\n" : "\nAll display tests passed\n", failures);
    return failures ? 1 : 0;
}
