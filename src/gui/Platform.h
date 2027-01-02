#pragma once
/// \file Platform.h
/// \brief What differs between the desktop program and the web (WebAssembly) version.
/// \ingroup gui
///
/// A web page cannot see the files of the user. The browser hands over the contents of a file
/// that the user selects, and saves a file by downloading it. The program works with copies
/// in a temporary folder in memory, so the rest of the code deals with paths in both versions.

#include <functional>

#include <QString>

class QWidget;

namespace rf::platform {

#ifdef Q_OS_WASM
constexpr bool kIsWeb = true;
#else
constexpr bool kIsWeb = false;
#endif

/// \brief Asks for a file and calls `open` with its path, unless the user cancels. On the web it is called later.
void openFile(QWidget* parent, const QString& title, const QString& filter, const std::function<void(const QString&)>& open);

/// \brief Asks where to save a file, on the web only for its name. Empty if the user cancels.
QString pathToSave(QWidget* parent, const QString& title, const QString& suggestedName, const QString& filter);

/// \brief Call it when the file is written. On the web this downloads it.
void finishSaving(const QString& path);

/// \brief Opens a page of the manual. Returns false if it is not found.
bool openManual(const QString& page);

/// \brief Prepares a window of its own, before it is first shown. A browser has no window manager: there the
/// window gets a frame and stays in front of the main window, in its lower half unless it is `large`.
void setUpWindow(QWidget* window, QWidget* mainWindow, bool large = false);

/// \brief On the web, the browser asks before it closes the page while there are unsaved changes.
void setUnsavedChanges(bool unsaved);

}  // namespace rf::platform
