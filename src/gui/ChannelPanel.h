#pragma once
/// \file ChannelPanel.h
/// Table of channel power and ACLR for every scope that has "Channel / ACLR"
/// enabled.

#include <QColor>
#include <QVector>
#include <QWidget>

#include "dsp/ChannelMeasurement.h"

class QLabel;
class QTableWidget;

namespace rf {

/// \brief Channel measurements of one scope, with its trace colour.
struct ScopeMeasurement {
    QString scopeName;
    QColor color;
    ChannelMeasurement measurement;
    QString evm;  ///< "1.23 %", or empty if it is not measured.
};

/// \brief Table of channel power and ACLR measurements.
class ChannelPanel : public QWidget {
    Q_OBJECT
public:
    explicit ChannelPanel(QWidget* parent = nullptr);

    void setMeasurements(const QVector<ScopeMeasurement>& measurements);

private:
    QTableWidget* table_;
    QLabel* hint_;
};

}  // namespace rf
