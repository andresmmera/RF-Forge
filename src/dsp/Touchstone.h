#pragma once
/// \file Touchstone.h
/// \brief Reader for Touchstone (.s1p, .s2p, ... .snp) S-parameter files.
/// \ingroup dsp
///
/// Supported: the "# <unit> S <RI|MA|DB> R <z0>" option line, any number of
/// ports (the port count comes from the file extension or "[Number of Ports]"),
/// data records that span several lines, and `!` comments. The classic
/// two-port column order (S11 S21 S12 S22) is handled.
///
/// Block models use ports 1 and 2 (input and output). Reference impedance is
/// assumed to be 50 ohm; other values are stored but not converted.

#include <vector>

#include <QString>

#include "dsp/TwoPort.h"

namespace rf {

/// \brief Parsed Touchstone S-parameter data with interpolation.
class Touchstone {
public:
    /// \brief Loads and parses a file.
    /// \throws std::runtime_error with a readable message on any problem.
    static Touchstone load(const QString& path);

    /// \brief Parses file contents (used by load() and by tests).
    /// \param text       File content.
    /// \param portCount  Number of ports, or 0 to read "[Number of Ports]".
    static Touchstone parse(const QString& text, int portCount);

    int ports() const { return ports_; }
    double referenceOhms() const { return z0_; }
    const std::vector<double>& frequenciesHz() const { return freq_; }

    /// \brief S(row, col) at a frequency, linearly interpolated (real and
    /// imaginary parts); held constant outside the tabulated range.
    Complex at(double freqHz, int row, int col) const;

    /// \brief Two-port S-parameters between ports 1 and 2.
    /// \throws std::runtime_error for one-port files.
    TwoPort twoPortAt(double freqHz) const;

private:
    int ports_ = 0;
    double z0_ = 50.0;
    std::vector<double> freq_;
    std::vector<std::vector<Complex>> data_;  ///< [frequency][row * ports + col]
};

}  // namespace rf
