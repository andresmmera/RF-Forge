// Tests of the main window: instrument windows, project tree and circuit cells (no test framework). Runs the real main window with the
// "offscreen" platform and operates the displays through their widgets, as a user would.

#include <cstdio>

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QTemporaryDir>
#include <QTimer>
#include <QTreeWidget>

#include "gui/InstrumentDisplay.h"
#include "gui/MainWindow.h"
#include "gui/ProjectTree.h"
#include "gui/PropertyEditor.h"
#include "gui/SchematicScene.h"
#include "gui/SchematicView.h"
#include "gui/SParamView.h"
#include "gui/SpectrumDisplay.h"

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
    const int circuitCell = 2;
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
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    testSpectrum();
    testNetwork();
    testCells();
    testUpdate();
    testSave();

    {  // closing the main window ends the program although a display is open
        MainWindow window;
        window.show();
        trigger(window, "Run spectrum");
        QTimer::singleShot(0, &window, &QWidget::close);
        QTimer::singleShot(5000, &window, [] { QCoreApplication::exit(1); });
        check(QApplication::exec() == 0, "Closing the main window ends the program");
    }
    std::printf(failures ? "\n%d FAILED\n" : "\nAll display tests passed\n", failures);
    return failures ? 1 : 0;
}
