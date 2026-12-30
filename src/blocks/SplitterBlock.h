#pragma once
/// \file SplitterBlock.h
/// \brief N-way power splitter (resistive or Wilkinson style).
/// \ingroup blocks
///
/// Splits one input into `ways` equal outputs. Each output carries 1/N of the
/// power (10 log N dB "splitting loss") plus an excess loss. Outputs are
/// isolated only in the S-parameter model; the time-domain run treats them as
/// independent copies.

#include "core/Block.h"

namespace rf {

/// \brief 1:N power splitter.
class SplitterBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("Splitter");
    explicit SplitterBlock(int id);

    Kind kind() const override { return Kind::Splitter; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    bool isPassive() const override { return true; }
    int outputCount() const override { return static_cast<int>(number("ways")); }
    std::vector<Signal> processPorts(const std::vector<const Signal*>& inputs, QStringList& log) const override;

protected:
    TwoPort modelTwoPort(double freqHz) const override;

private:
    /// Power transmission from the input to one output (linear, <= 1/N).
    double transmission() const;
};

}  // namespace rf
