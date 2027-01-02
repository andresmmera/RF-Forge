#pragma once
/// \file ParameterSweep.h
/// \brief Repeats the time-domain simulation and the cascade analysis for several values of one parameter.
/// \ingroup core

#include <functional>
#include <vector>

#include <QString>
#include <QStringList>

#include "core/Circuit.h"

namespace rf {

/// \brief What to sweep.
struct SweepSetup {
    int blockId = 0;
    QString parameter;  ///< Key of a number parameter of the block.
    double start = 0.0;
    double stop = 0.0;
    int points = 11;
};

/// \brief Measured quantities. Those of a channel need "Channel / ACLR" in the scope, and the EVM its own switch.
enum class SweepQuantity { Power, ChannelPower, Aclr, Evm, Gain, NoiseFigure, Oip3 };

/// \brief Name and unit of a quantity.
struct SweepQuantityInfo {
    SweepQuantity quantity;
    QString key;  ///< For the project file.
    QString name;
    QString unit;
};
const std::vector<SweepQuantityInfo>& sweepQuantities();

/// \brief One quantity at one scope versus the parameter.
struct SweepCurve {
    SweepQuantity quantity = SweepQuantity::Power;
    int scopeId = 0;
    QString scopeName;
    std::vector<double> x, y;  ///< Only the points with a value.
};

/// \brief Result of runParameterSweep().
struct SweepResult {
    std::vector<SweepCurve> curves;
    QStringList log;         ///< Errors; the same one only once.
    bool cancelled = false;  ///< The points until then are kept.
};

/// \brief Values of the parameter: evenly spaced, whole numbers if the parameter has no decimals.
std::vector<double> sweepValues(const Circuit& circuit, const SweepSetup& setup);

/// \brief Runs the sweep on a copy of the circuit.
/// \param progress Called before every point with its index; returns false to stop.
/// \throws std::runtime_error if the block or the parameter does not exist or the range is empty.
SweepResult runParameterSweep(const Circuit& circuit, const SweepSetup& setup, std::size_t fftSize,
                              const std::function<bool(int)>& progress = {});

}  // namespace rf
