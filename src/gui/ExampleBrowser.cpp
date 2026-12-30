#include "gui/ExampleBrowser.h"

#include <algorithm>
#include <cmath>

#include <QAction>
#include <QFile>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QResizeEvent>
#include <QScrollBar>
#include <QTextBrowser>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>

#include "gui/GraphItem.h"
#include "gui/SchematicScene.h"

namespace rf {
namespace {

const char* const kIndexPage = "qrc:/examples/html/index.html";
constexpr int kThumbnailWidth = 240;
constexpr int kPageMargin = 16;

/// Draws the schematic of a cell without its graphs, which are empty until a run. No larger than on the sheet.
QImage drawSchematic(const QString& example, int cell, int maxWidth, int maxHeight, qreal pixelRatio) {
    QFile file(":/examples/" + example + ".rfproj");
    Project project;
    QString error;
    if (!file.open(QIODevice::ReadOnly) || !project.fromJson(QJsonDocument::fromJson(file.readAll()).object(), &error) ||
        cell < 0 || cell >= project.cellCount()) {
        return {};
    }
    SchematicScene scene(project.cell(cell));
    scene.rebuild();
    QRectF area;
    for (QGraphicsItem* item : scene.items()) {
        if (dynamic_cast<GraphItem*>(item)) item->hide();
        else area |= item->sceneBoundingRect();
    }
    area = area.adjusted(-20, -20, 20, 20) & scene.frameRect().adjusted(2, 2, -2, -2);  // without the frame of the sheet
    const qreal scale = std::min({1.0, maxWidth / area.width(), maxHeight / area.height()});
    const QSizeF size = area.size() * scale;
    QImage image((size * pixelRatio).toSize(), QImage::Format_RGB32);
    image.setDevicePixelRatio(pixelRatio);
    image.fill(Qt::white);
    QPainter painter(&image);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    scene.render(&painter, QRectF(QPointF(0, 0), size), area);
    return image;
}

/// QTextBrowser that draws the "schematic:" and "thumbnail:" pictures of the pages, as wide as the window allows.
class Pages : public QTextBrowser {
public:
    Pages() {
        QPalette light = palette();  // the pages and the schematics are black on white in any desktop theme
        light.setColor(QPalette::Base, Qt::white);
        light.setColor(QPalette::Text, QColor("#1f2933"));
        setPalette(light);
        document()->setDocumentMargin(kPageMargin);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);  // the pictures are fitted to the width before the height is known
        setOpenLinks(false);  // the window decides what each link does
        redraw_.setSingleShot(true);
        redraw_.setInterval(150);
        connect(&redraw_, &QTimer::timeout, this, [this] {
            const int position = verticalScrollBar()->value();
            reload();
            verticalScrollBar()->setValue(position);
        });
    }

protected:
    QVariant loadResource(int type, const QUrl& url) override {
        const bool thumbnail = url.scheme() == "thumbnail";
        if (!thumbnail && url.scheme() != "schematic") return QTextBrowser::loadResource(type, url);
        const QString example = url.path().section('/', 0, 0);
        const int cell = url.path().section('/', 1).toInt();
        if (thumbnail) return drawSchematic(example, cell, kThumbnailWidth, kThumbnailWidth / 2, devicePixelRatioF());
        drawnWidth_ = viewport()->width();
        return drawSchematic(example, cell, std::max(300, drawnWidth_ - 2 * kPageMargin), 4000, devicePixelRatioF());
    }

    void resizeEvent(QResizeEvent* event) override {
        QTextBrowser::resizeEvent(event);
        if (drawnWidth_ > 0 && drawnWidth_ != viewport()->width()) redraw_.start();
    }

private:
    QTimer redraw_;
    int drawnWidth_ = 0;  ///< Width of the page when its schematics were drawn.
};

}  // namespace

ExampleBrowser::ExampleBrowser() : pages_(new Pages) {
    setAttribute(Qt::WA_QuitOnClose, false);  // the program ends with the main window
    setWindowTitle(tr("Example projects - RF-Forge"));
    resize(980, 860);

    auto* toolbar = new QToolBar;
    QAction* back = toolbar->addAction(tr("◀ Back"), pages_, &QTextBrowser::backward);
    QAction* forward = toolbar->addAction(tr("Forward ▶"), pages_, &QTextBrowser::forward);
    toolbar->addSeparator();
    toolbar->addAction(tr("All examples"), this, [this] { pages_->setSource(QUrl(kIndexPage)); });
    back->setShortcut(QKeySequence::Back);
    forward->setShortcut(QKeySequence::Forward);
    back->setEnabled(false);
    forward->setEnabled(false);
    connect(pages_, &QTextBrowser::backwardAvailable, back, &QAction::setEnabled);
    connect(pages_, &QTextBrowser::forwardAvailable, forward, &QAction::setEnabled);

    connect(pages_, &QTextBrowser::anchorClicked, this, [this](const QUrl& url) {
        if (url.scheme() == "open") emit openRequested(url.path(), url.fragment().toInt());
        else if (url.scheme() == "manual") emit manualRequested(url.path());
        else pages_->setSource(url);
    });

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(toolbar);
    layout->addWidget(pages_, 1);
    pages_->setSource(QUrl(kIndexPage));
}

}  // namespace rf
