#pragma once
/// \file FilterBlock.h
/// Butterworth-shaped magnitude filter (low-pass, high-pass, band-pass,
/// band-stop) applied in the frequency domain, with insertion loss.
///
/// The response is zero-phase (magnitude only), so group delay and phase
/// distortion are not modelled. The response is evaluated at the *absolute*
/// RF frequency (signal centre frequency + baseband offset).

#include <memory>

#include "core/Block.h"
#include "dsp/FilterPrototype.h"

namespace rf {

/// \brief Low-pass / high-pass / band-pass / band-stop filter with Butterworth, Chebyshev or elliptic response.
class FilterBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("Filter");

    explicit FilterBlock(int id);

    Kind kind() const override { return Kind::Filter; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    bool isPassive() const override { return true; }
    Signal process(const Signal* input, QStringList& log) const override;
    TwoPort modelTwoPort(double freqHz) const override;
    double noiseFigureDb(double centerFreqHz) const override;
    bool isParameterVisible(const QString& key) const override;

private:
    /// Linear *power* response at an absolute frequency (excluding insertion loss).
    double powerResponse(double absoluteFreqHz) const;
    /// The low-pass prototype for the current parameters (cached, rebuilt when they change).
    const FilterPrototype& prototype() const;

    mutable std::shared_ptr<FilterPrototype> prototype_;
    mutable QString prototypeKey_;
};

}  // namespace rf
