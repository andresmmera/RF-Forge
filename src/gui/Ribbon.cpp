#include "gui/Ribbon.h"

#include <algorithm>

#include <QFontMetrics>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QToolButton>
#include <QVBoxLayout>

#include "core/BlockFactory.h"
#include "gui/BlockSymbols.h"
#include "gui/Style.h"

namespace rf {

Ribbon::Ribbon(QWidget* parent) : QTabWidget(parent) {
    setDocumentMode(true);
    setFixedHeight(112);

    // Pages and groups keep the order in which the catalog lists them.
    QStringList tabs;
    QMap<QString, QStringList> groupsOfTab;
    for (const auto& e : BlockFactory::catalog()) {
        if (!tabs.contains(e.ribbonTab)) tabs << e.ribbonTab;
        if (!groupsOfTab[e.ribbonTab].contains(e.ribbonGroup)) groupsOfTab[e.ribbonTab] << e.ribbonGroup;
    }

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
                auto* button = new QToolButton;
                button->setIcon(BlockSymbols::icon(e.kind, QSize(44, 34)));
                button->setIconSize(QSize(44, 34));
                QString label = e.typeName;
                label.replace(' ', '\n');
                button->setText(label);
                button->setToolTip("<b>" + e.typeName + "</b><br>" + e.tooltip);
                button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
                button->setAutoRaise(true);
                button->setFont(pixelFont(11));
                const int textWidth = QFontMetrics(button->font()).size(0, label).width();
                button->setFixedSize(std::max(66, textWidth + 12), 68);
                const QString type = e.typeName;
                connect(button, &QToolButton::clicked, this, [this, type] { emit blockRequested(type); });
                buttonRow->addWidget(button);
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
        addTab(page, label);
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
