#pragma once
/// \file ExampleBrowser.h
/// \brief Window with the HTML pages of the example projects.
/// \ingroup gui
///
/// The pages (":/examples/html", written by docs/tools/examples.py) list the examples by architecture and explain each one.
/// They contain no pictures of the schematics: the program draws them from the projects, so they are always up to date.
/// The window is independent of the main window and can stay open next to the schematic while the user works.

#include <QWidget>

class QTextBrowser;

namespace rf {

/// \brief Browses the example projects and asks the main window to open them.
class ExampleBrowser : public QWidget {
    Q_OBJECT
public:
    ExampleBrowser();

    QTextBrowser* pages() const { return pages_; }

signals:
    /// The user wants to work with an example ("01_lte_..."), starting at one of its cells.
    void openRequested(const QString& example, int cell);
    /// The user followed a link to a page of the manual.
    void manualRequested(const QString& page);

private:
    QTextBrowser* pages_;
};

}  // namespace rf
