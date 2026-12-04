#pragma once
/// \file SourceBlock.h
/// Signal generator: LTE/NR-like OFDM, two-tone, multitone, or IQ file.

#include "core/Block.h"

namespace rf {

/// \brief Signal generator: OFDM, two-tone, multitone (complex or real passband), IQ file.
class SourceBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("Source");

    explicit SourceBlock(int id);

    Kind kind() const override { return Kind::Source; }
    int inputCount() const override { return 0; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    Signal process(const Signal* input, QStringList& log) const override;
    bool isParameterVisible(const QString& key) const override;

private:
    enum class Mode { Ofdm, TwoTone, Multitone, File };
    Mode mode() const;
    bool isRealPassband() const { return text("representation").startsWith("Real"); }

    Signal makeOfdm() const;
    Signal makeTwoTone() const;
    Signal makeMultitone() const;
    Signal makeFromFile() const;
};

}  // namespace rf
