#pragma once
/// \file InterceptMeterBlock.h
/// Intercept point meter: a two-tone generator and a selective receiver. The device
/// under test is the chain of blocks between its two ports, as for the network
/// analyzer: each port can be wired to the input or to the output of the chain. The
/// generator is always the port at the input.
///
/// The measurement is done by runInterceptAnalysis() (core/InterceptAnalysis.h). The
/// block plays no part in the time-domain simulation of the sources.

#include "core/Block.h"

namespace rf {

/// \brief Intercept point meter: settings for runInterceptAnalysis(), and the last result to show on the sheet.
class InterceptMeterBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("Intercept Point Meter");

    explicit InterceptMeterBlock(int id);

    Kind kind() const override { return Kind::InterceptMeter; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    QString inputName(int) const override { return QStringLiteral("Port 2"); }
    QString outputName(int) const override { return QStringLiteral("Port 1"); }
    Signal process(const Signal* input, QStringList& log) const override;

    /// \brief The measured values, written on the block (two lines at most; empty: not measured). Not saved.
    void setReading(const QString& reading) { reading_ = reading; }
    const QString& reading() const { return reading_; }

private:
    QString reading_;
};

}  // namespace rf
