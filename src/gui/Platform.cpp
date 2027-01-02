#include "gui/Platform.h"

#include <algorithm>

#include <QApplication>
#include <QEvent>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QPointer>
#include <QTimer>
#include <QUrl>

#ifdef Q_OS_WASM
#include <emscripten/val.h>
#endif

namespace rf::platform {

#ifdef Q_OS_WASM

namespace {

/// Files that the user opened and files to be downloaded are in different folders, so that they never mix.
QString temporaryPath(const QString& folder, const QString& name) {
    const QDir dir(QDir::tempPath() + "/rf-forge/" + folder);
    dir.mkpath(".");
    return dir.filePath(QFileInfo(name).fileName());
}

/// The browser version of Qt brings the main window to the front with every click, where it would hide the
/// other windows. This brings them back, the one used last on top.
class WindowStack : public QObject {
public:
    explicit WindowStack(QWidget* mainWindow) : QObject(mainWindow), mainWindow_(mainWindow) {
        later_.setSingleShot(true);
        connect(&later_, &QTimer::timeout, this, [this] {
            // A menu must stay above, and a button being pressed would lose its click.
            if (QApplication::activePopupWidget() || QGuiApplication::mouseButtons() != Qt::NoButton) return later_.start(100);
            if (QApplication::activeModalWidget()) return;
            windows_.removeAll(nullptr);
            const auto windows = windows_;
            for (QWidget* window : windows) if (window->isVisible()) window->raise();
        });
        qApp->installEventFilter(this);
    }
    void add(QWidget* window) { windows_.append(window); }

protected:
    bool eventFilter(QObject* object, QEvent* event) override {
        const auto type = event->type();
        if (type == QEvent::MouseButtonPress || type == QEvent::MouseButtonRelease || type == QEvent::WindowActivate) {
            auto* widget = qobject_cast<QWidget*>(object);
            QWidget* window = widget ? widget->window() : nullptr;
            if (window == mainWindow_) later_.start(0);
            else if (type == QEvent::MouseButtonPress && windows_.removeAll(window) > 0) windows_.append(window);
        }
        return QObject::eventFilter(object, event);
    }

private:
    QWidget* mainWindow_;
    QList<QPointer<QWidget>> windows_;
    QTimer later_;
};

}  // namespace

void openFile(QWidget*, const QString&, const QString& filter, const std::function<void(const QString&)>& open) {
    QFileDialog::getOpenFileContent(filter, [open](const QString& name, const QByteArray& content) {
        if (name.isEmpty()) return;  // cancelled
        // Later: `open` may show a dialog, which is not possible inside the callback of the browser.
        QTimer::singleShot(0, qApp, [open, name, content] {
            const QString path = temporaryPath("opened", name);
            QFile file(path);
            if (!file.open(QIODevice::WriteOnly)) return;
            file.write(content);
            file.close();
            open(path);
        });
    });
}

QString pathToSave(QWidget* parent, const QString& title, const QString& suggestedName, const QString&) {
    bool ok = false;
    const QString name = QInputDialog::getText(parent, title, QObject::tr("File name:"), QLineEdit::Normal, suggestedName, &ok).trimmed();
    return ok && !name.isEmpty() ? temporaryPath("saved", name) : QString();
}

void finishSaving(const QString& path) {
    QFile file(path);
    if (file.open(QIODevice::ReadOnly)) QFileDialog::saveFileContent(file.readAll(), QFileInfo(path).fileName());
}

bool openManual(const QString& page) {  // published next to the program
    const QUrl here(QString::fromStdString(emscripten::val::global("location")["href"].as<std::string>()));
    return QDesktopServices::openUrl(here.resolved(QUrl("manual/" + page)));
}

void setUpWindow(QWidget* window, QWidget* mainWindow, bool large) {
    const QSize page = mainWindow->size();
    const QSize size = window->size().boundedTo(QSize(page.width() * 8 / 10, page.height() * (large ? 8 : 5) / 10)).expandedTo(window->minimumSizeHint());
    window->setParent(mainWindow, Qt::Dialog | Qt::WindowTitleHint | Qt::WindowMaximizeButtonHint | Qt::WindowCloseButtonHint);
    window->resize(size);
    static int shift = 0;  // not exactly on top of each other
    shift = (shift + 1) % 6;
    window->move(std::max(0, page.width() - size.width() - 10 - 24 * shift), std::max(0, page.height() - size.height() - 40 - 28 * shift));
    static QPointer<WindowStack> stack;
    if (!stack) stack = new WindowStack(mainWindow);
    stack->add(window);
}

void setUnsavedChanges(bool unsaved) { emscripten::val::global("window").set("rfForgeUnsaved", unsaved); }

#else

void openFile(QWidget* parent, const QString& title, const QString& filter, const std::function<void(const QString&)>& open) {
    const QString path = QFileDialog::getOpenFileName(parent, title, QString(), filter);
    if (!path.isEmpty()) open(path);
}

QString pathToSave(QWidget* parent, const QString& title, const QString& suggestedName, const QString& filter) {
    return QFileDialog::getSaveFileName(parent, title, suggestedName, filter);
}

void finishSaving(const QString&) {}

bool openManual(const QString& page) {
    const QString file = "/docs/html/" + page;
    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
#ifdef RFSIM_SOURCE_DIR
        QString(RFSIM_SOURCE_DIR) + file,
#endif
        appDir + "/.." + file, appDir + file, appDir + "/../.." + file, QDir::currentPath() + file};
    for (const QString& path : candidates) {
        if (QFileInfo::exists(path)) return QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absoluteFilePath()));
    }
    return false;
}

void setUpWindow(QWidget*, QWidget*, bool) {}
void setUnsavedChanges(bool) {}

#endif

}  // namespace rf::platform
