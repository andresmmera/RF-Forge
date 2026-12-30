#include "gui/ProjectTree.h"

#include <QHeaderView>
#include <QMenu>
#include <QSet>
#include <QSignalBlocker>
#include <QToolBar>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "gui/BlockSymbols.h"

namespace rf {
namespace {

enum Role { CellRole = Qt::UserRole, BlockRole, LevelRole };

int cellOf(const QTreeWidgetItem* item) { return item && item->data(0, CellRole).isValid() ? item->data(0, CellRole).toInt() : -1; }
bool isCell(const QTreeWidgetItem* item) { return cellOf(item) >= 0 && !item->data(0, BlockRole).isValid(); }

}  // namespace

ProjectTree::ProjectTree(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto* bar = new QToolBar;
    bar->addAction(tr("+ System cell"), this, [this] { emit newCellRequested(CellLevel::System); })
        ->setToolTip(tr("New cell with a block diagram: sources, amplifiers, filters, scopes..."));
    bar->addAction(tr("+ Circuit cell"), this, [this] { emit newCellRequested(CellLevel::Circuit); })
        ->setToolTip(tr("New cell with a circuit: R, L, C, lines, S-parameter files... Its result is a set of S-parameters"));
    layout->addWidget(bar);

    tree_ = new QTreeWidget;
    tree_->setObjectName("projectTree");
    tree_->setColumnCount(2);
    tree_->setHeaderHidden(true);
    tree_->header()->setStretchLastSection(true);
    tree_->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tree_->setContextMenuPolicy(Qt::CustomContextMenu);
    layout->addWidget(tree_, 1);

    // Activation by mouse or keyboard; itemClicked alone would leave out the arrow keys + Enter.
    connect(tree_, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* item) { request(item); });
    connect(tree_, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem* item) { request(item); });
    connect(tree_, &QTreeWidget::customContextMenuRequested, this, &ProjectTree::showMenu);
}

void ProjectTree::request(QTreeWidgetItem* item) {
    const int cell = cellOf(item);
    if (cell < 0) return;
    if (item->data(0, BlockRole).isValid()) emit blockRequested(cell, item->data(0, BlockRole).toInt());
    else emit cellRequested(cell);
}

void ProjectTree::setProject(const Project& project, int currentCell) {
    QSet<QString> expanded, collapsedGroups;
    for (int g = 0; tree_->topLevelItemCount() > 0 && g < tree_->topLevelItem(0)->childCount(); ++g) {
        const QTreeWidgetItem* group = tree_->topLevelItem(0)->child(g);
        if (!group->isExpanded()) collapsedGroups.insert(group->text(0));
        for (int i = 0; i < group->childCount(); ++i) {
            if (group->child(i)->isExpanded()) expanded.insert(group->child(i)->text(0));
        }
    }
    const QSignalBlocker blocker(tree_);
    tree_->clear();
    auto* root = new QTreeWidgetItem(tree_, {project.name()});
    root->setExpanded(true);
    for (const CellLevel level : {CellLevel::System, CellLevel::Circuit}) {
        auto* group = new QTreeWidgetItem(root, {level == CellLevel::System ? tr("System level") : tr("Custom blocks")});
        group->setData(0, LevelRole, static_cast<int>(level));
        for (int i = 0; i < project.cellCount(); ++i) {
            const Project::Cell& cell = project.cell(i);
            if (cell.circuit.level() != level) continue;
            auto* item = new QTreeWidgetItem(group, {cell.name});
            item->setData(0, CellRole, i);
            for (const auto& block : cell.circuit.blocks()) {
                if (block->kind() == Block::Kind::Ground) continue;  // nothing to inspect
                const QString detail = block->kind() == Block::Kind::Cell ? "→ " + block->text("cell") : block->typeName();
                auto* child = new QTreeWidgetItem(item, {block->name(), detail});
                child->setData(0, CellRole, i);
                child->setData(0, BlockRole, block->id());
                child->setIcon(0, BlockSymbols::icon(block->kind(), QSize(22, 17)));
                child->setForeground(1, palette().color(QPalette::PlaceholderText));
                child->setToolTip(0, block->summary());
            }
            item->setExpanded(expanded.contains(cell.name));
        }
        group->setExpanded(!collapsedGroups.contains(group->text(0)));
    }
    setCurrentCell(currentCell);
}

void ProjectTree::setCurrentCell(int cell) {
    currentCell_ = cell;
    if (tree_->topLevelItemCount() == 0) return;
    for (int g = 0; g < tree_->topLevelItem(0)->childCount(); ++g) {
        QTreeWidgetItem* group = tree_->topLevelItem(0)->child(g);
        for (int i = 0; i < group->childCount(); ++i) {
            QTreeWidgetItem* item = group->child(i);
            const bool current = cellOf(item) == cell;
            QFont font = tree_->font();
            font.setBold(current);
            item->setFont(0, font);
            if (!current) continue;
            currentIsSystem_ = group->data(0, LevelRole).toInt() == static_cast<int>(CellLevel::System);
            if (cellOf(tree_->currentItem()) != cell) tree_->setCurrentItem(item);
        }
    }
}

void ProjectTree::showMenu(const QPoint& position) {
    const QTreeWidgetItem* item = tree_->itemAt(position);
    const int cell = cellOf(item);
    QMenu menu;
    if (isCell(item)) {
        const bool circuit = item->parent()->data(0, LevelRole).toInt() == static_cast<int>(CellLevel::Circuit);
        menu.addAction(tr("Open"), this, [this, cell] { emit cellRequested(cell); });
        if (circuit) {
            menu.addAction(tr("Place in the open system cell"), this, [this, cell] { emit placeRequested(cell); })->setEnabled(currentIsSystem_);
        }
        menu.addSeparator();
        menu.addAction(tr("Rename…"), this, [this, cell] { emit renameRequested(cell); });
        menu.addAction(tr("Duplicate"), this, [this, cell] { emit duplicateRequested(cell); });
        menu.addAction(tr("Sheet properties (title block)…"), this, [this, cell] { emit sheetRequested(cell); });
        menu.addAction(tr("Delete…"), this, [this, cell] { emit deleteRequested(cell); });
        menu.addSeparator();
    }
    menu.addAction(tr("New system cell"), this, [this] { emit newCellRequested(CellLevel::System); });
    menu.addAction(tr("New circuit cell"), this, [this] { emit newCellRequested(CellLevel::Circuit); });
    menu.exec(tree_->viewport()->mapToGlobal(position));
}

}  // namespace rf
