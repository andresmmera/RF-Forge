#include "gui/Ribbon.h"

#include <algorithm>

#include <QFontMetrics>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

#include "core/BlockFactory.h"
#include "gui/BlockSymbols.h"
#include "gui/Style.h"

namespace rf {
namespace {
const char* const kGraphGroup = "Graphs";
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

    for (const char* tab : {"Instruments", "Analysis"}) groupsOfTab[tab] << kGraphGroup;  // graphs are not blocks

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
                for (const QString& type : circuit ? QStringList{"Network"} : QStringList{"Spectrum", "Network"}) {
                    const bool spectrum = type == "Spectrum";
                    auto* button = makeButton(BlockSymbols::icon(spectrum ? Block::Kind::Scope : Block::Kind::Analyzer, QSize(44, 34)), type + " Graph",
                                              spectrum ? tr("Graph on the sheet with the traces of a spectrum display")
                                                       : tr("Graph on the sheet with the S-parameters of a network display"));
                    connect(button, &QToolButton::clicked, this, [this, type] { emit graphRequested(type); });
                    buttonRow->addWidget(button);
                }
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
