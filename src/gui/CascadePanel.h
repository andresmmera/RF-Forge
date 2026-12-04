#pragma once
/// \file CascadePanel.h
/// \brief Table with the cascade (Friis) budget of every scope's signal path.
/// \ingroup gui

#include <vector>

#include <QWidget>

#include "core/CascadeAnalysis.h"

class QTableWidget;
class QLabel;

namespace rf {

/// \brief Table of the cascade budget of every scope path.
class CascadePanel : public QWidget {
    Q_OBJECT
public:
    explicit CascadePanel(QWidget* parent = nullptr);
    void setResults(const std::vector<CascadeResult>& results);

private:
    QTableWidget* table_;
    QLabel* hint_;
};

}  // namespace rf
