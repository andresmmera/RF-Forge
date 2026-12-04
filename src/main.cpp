#include <cstdio>

#include <QApplication>

#include "gui/MainWindow.h"

/// Usage:
///   RfSpectrumSim                                   start the GUI (opens the first example)
///   RfSpectrumSim project.rfproj                    start the GUI with a project
///   RfSpectrumSim --export-pdf out.pdf [project]    headless: write the PDF report and exit
int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("RF Spectrum Simulator");
    const QStringList args = QCoreApplication::arguments();

    rf::MainWindow window;
    const int pdf = static_cast<int>(args.indexOf("--export-pdf"));
    if (pdf > 0 && pdf + 1 < args.size()) {
        if (pdf + 2 < args.size() && !window.openProjectFile(args[pdf + 2])) return 2;
        QString error;
        if (!window.exportReportTo(args[pdf + 1], &error)) {
            std::fprintf(stderr, "%s\n", qPrintable(error));
            return 1;
        }
        return 0;
    }
    if (args.size() > 1 && !args[1].startsWith("--")) window.openProjectFile(args[1]);
    window.show();
    return app.exec();
}
