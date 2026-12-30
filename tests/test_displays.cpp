// Tests of the instrument windows (no test framework). Runs the real main window with the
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
#include <QTabBar>
#include <QTemporaryDir>
#include <QTimer>

#include "gui/InstrumentDisplay.h"
#include "gui/MainWindow.h"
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
    auto* tabs = window.findChild<QTabBar*>("cellTabs");
    trigger(window, "Duplicate cell");
    const int copy = tabs->currentIndex();
    check(copy > 0 && find("Spectrum 2")->plot()->markerCount() == 2, "A duplicated cell gets the display settings");
    check(!find("Spectrum 1")->isVisible(), "The displays of the other cell are closed");
    find("Spectrum 2")->plot()->clearMarkers();
    tabs->setCurrentIndex(0);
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
    window.findChild<QTabBar*>("cellTabs")->setCurrentIndex(1);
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
