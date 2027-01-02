#include "gui/Ribbon.h"

#include <algorithm>

#include <QFontMetrics>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

#include "core/BlockFactory.h"
#include "gui/BlockSymbols.h"
#include "gui/Style.h"

namespace rf {
namespace {
const char* const kGraphGroup = "Graphs";
const char* const kNoteGroup = "Notes";

/// Icon of a text block (lines of text) or of an image (hills and a sun).
QIcon noteIcon(bool image, const QSize& size) {
    const qreal ratio = 2.0;  // crisp on high-resolution screens
    QPixmap pixmap(size * ratio);
    pixmap.setDevicePixelRatio(ratio);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF tile(1, 1, size.width() - 2, size.height() - 2);
    p.setPen(QPen(QColor("#34495e"), 1.2));
    p.setBrush(Qt::white);
    p.drawRoundedRect(tile, 5, 5);
    p.translate(tile.center());
    p.setPen(QPen(QColor("#2c3e50"), 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (image) {
        p.drawPolyline(QPolygonF({{-14, 9}, {-5, -3}, {1, 4}, {6, -1}, {14, 9}}));
        p.drawEllipse(QPointF(6, -7), 2.5, 2.5);
    } else {
        p.setFont(pixelFont(17, true));
        p.drawText(QRectF(-18, -12, 16, 24), Qt::AlignCenter, "T");
        for (const auto& [y, x] : {std::pair(-6, 14), std::pair(0, 14), std::pair(6, 8)}) p.drawLine(QPointF(1, y), QPointF(x, y));
    }
    return QIcon(pixmap);
}
}

QToolButton* Ribbon::makeButton(const QIcon& icon, QString label, const QString& tooltip) {
    auto* button = new QToolButton;
    button->setIcon(icon);
    button->setIconSize(QSize(44, 34));
    button->setToolTip("<b>" + label + "</b><br>" + tooltip);
    button->setText(label.replace(' ', '\n'));
    button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    button->setAutoRaise(true);
    button->setFont(pixelFont(11));
    button->setFixedSize(std::max(66, QFontMetrics(button->font()).size(0, label).width() + 12), 68);
    return button;
}

Ribbon::Ribbon(QWidget* parent) : QTabWidget(parent) {
    setDocumentMode(true);
    setFixedHeight(124);

    // Pages and groups keep the order in which the catalog lists them.
    QStringList tabs;
    QMap<QString, QStringList> groupsOfTab;
    for (const auto& e : BlockFactory::catalog()) {
        if (!tabs.contains(e.ribbonTab)) tabs << e.ribbonTab;
        if (!groupsOfTab[e.ribbonTab].contains(e.ribbonGroup)) groupsOfTab[e.ribbonTab] << e.ribbonGroup;
    }

    for (const char* tab : {"Instruments", "Analysis"}) groupsOfTab[tab] << kGraphGroup << kNoteGroup;  // these are not blocks

    for (const QString& tab : tabs) {
        auto* page = new QWidget;
        auto* pageLayout = new QHBoxLayout(page);
        pageLayout->setContentsMargins(6, 4, 6, 2);
        pageLayout->setSpacing(4);

        for (const QString& group : groupsOfTab[tab]) {
            auto* groupWidget = new QWidget;
            auto* groupLayout = new QVBoxLayout(groupWidget);
            groupLayout->setContentsMargins(0, 0, 0, 0);
            groupLayout->setSpacing(1);
            auto* buttonRow = new QHBoxLayout;
            buttonRow->setSpacing(2);

            for (const auto& e : BlockFactory::catalog()) {
                if (e.ribbonTab != tab || e.ribbonGroup != group) continue;
                auto* button = makeButton(BlockSymbols::icon(e.kind, QSize(44, 34)), e.typeName, e.tooltip);
                const QString type = e.typeName;
                connect(button, &QToolButton::clicked, this, [this, type] { emit blockRequested(type); });
                buttonRow->addWidget(button);
            }
            if (group == kGraphGroup) {
                const bool circuit = tab == "Analysis";
                for (const QString& type : circuit ? QStringList{"Network"} : QStringList{"Spectrum", "Network", "Noise", "Intercept"}) {
                    const Block::Kind kind = type == "Spectrum" ? Block::Kind::Scope : type == "Noise" ? Block::Kind::NoiseAnalyzer
                                                                                : type == "Intercept" ? Block::Kind::InterceptMeter : Block::Kind::Analyzer;
                    const QString tip = type == "Spectrum" ? tr("Graph on the sheet with the traces of a spectrum display")
                                        : type == "Noise"  ? tr("Graph on the sheet with the noise figure and gain of a noise display")
                                        : type == "Intercept" ? tr("Graph on the sheet with the intercept points of an intercept display")
                                                           : tr("Graph on the sheet with the S-parameters of a network display");
                    auto* button = makeButton(BlockSymbols::icon(kind, QSize(44, 34)), type + " Graph", tip);
                    connect(button, &QToolButton::clicked, this, [this, type] { emit graphRequested(type); });
                    buttonRow->addWidget(button);
                }
            }
            if (group == kNoteGroup) {
                auto* text = makeButton(noteIcon(false, QSize(44, 34)), "Text Block", tr("Formatted text on the sheet, written in markdown"));
                connect(text, &QToolButton::clicked, this, &Ribbon::textRequested);
                buttonRow->addWidget(text);
                auto* image = makeButton(noteIcon(true, QSize(44, 34)), "Paste Image", tr("Puts the image of the clipboard on the sheet (Ctrl+V)"));
                connect(image, &QToolButton::clicked, this, &Ribbon::imageRequested);
                buttonRow->addWidget(image);
            }
            groupLayout->addLayout(buttonRow);
            auto* title = new QLabel(group);
            title->setAlignment(Qt::AlignCenter);
            title->setStyleSheet("color: #666; font-size: 10px;");
            groupLayout->addWidget(title);
            pageLayout->addWidget(groupWidget);

            auto* separator = new QFrame;
            separator->setFrameShape(QFrame::VLine);
            separator->setFrameShadow(QFrame::Sunken);
            pageLayout->addWidget(separator);
        }
        pageLayout->addStretch(1);
        QString label = tab;
        label.replace("&", "&&");  // a single & would be read as a keyboard mnemonic
        auto* scroll = new QScrollArea;  // otherwise the longest page would set the minimum width of the window
        scroll->setWidget(page);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        addTab(scroll, label);
        for (const auto& e : BlockFactory::catalog()) {
            if (e.ribbonTab == tab) { pageLevels_.append(e.level); break; }
        }
    }
    setLevel(CellLevel::System);
}

void Ribbon::setLevel(CellLevel level) {
    for (int i = 0; i < count(); ++i) setTabVisible(i, pageLevels_[i] == level);
    if (!isTabVisible(currentIndex())) setCurrentIndex(static_cast<int>(pageLevels_.indexOf(level)));
}

}  // namespace rf
