#include "core/BlockFactory.h"

#include "blocks/AdcBlock.h"
#include "blocks/AmplifierBlock.h"
#include "blocks/AntennaBlock.h"
#include "blocks/AttenuatorBlock.h"
#include "blocks/CombinerBlock.h"
#include "blocks/CouplerBlock.h"
#include "blocks/DiplexerBlock.h"
#include "blocks/FilterBlock.h"
#include "blocks/IsolatorBlock.h"
#include "blocks/LineBlock.h"
#include "blocks/MixerBlock.h"
#include "blocks/NetworkAnalyzerBlock.h"
#include "blocks/PathLossBlock.h"
#include "blocks/ScopeBlock.h"
#include "blocks/SourceBlock.h"
#include "blocks/SplitterBlock.h"
#include "blocks/TiltBlock.h"

namespace rf::BlockFactory {
namespace {

struct Entry {
    CatalogEntry info;
    std::unique_ptr<Block> (*make)(int id);
};

template <class T>
std::unique_ptr<Block> makeBlock(int id) { return std::make_unique<T>(id); }

/// The single place where block types are registered.
const std::vector<Entry>& registry() {
    static const std::vector<Entry> entries = {
        {{SourceBlock::kTypeName, Block::Kind::Source, "Sources & Gain", "Sources",
          "Signal generator: LTE/NR/Wi-Fi OFDM, two-tone, multitone (CATV), IQ file"}, &makeBlock<SourceBlock>},
        {{AmplifierBlock::kTypeName, Block::Kind::Amplifier, "Sources & Gain", "Gain",
          "Amplifier / LNA / PA with gain, noise figure, P1dB, IP3, IP2"}, &makeBlock<AmplifierBlock>},
        {{TiltBlock::kTypeName, Block::Kind::Tilt, "Sources & Gain", "Gain",
          "Gain slope / equalizer across a band"}, &makeBlock<TiltBlock>},
        {{AdcBlock::kTypeName, Block::Kind::Adc, "Sources & Gain", "Digital",
          "Analog-to-digital converter: quantization noise and clipping"}, &makeBlock<AdcBlock>},

        {{AttenuatorBlock::kTypeName, Block::Kind::Attenuator, "Passive", "Loss & lines",
          "Matched attenuator (pad)"}, &makeBlock<AttenuatorBlock>},
        {{LineBlock::kTypeName, Block::Kind::Line, "Passive", "Loss & lines",
          "Transmission line / coax cable with delay and frequency-dependent loss"}, &makeBlock<LineBlock>},
        {{IsolatorBlock::kTypeName, Block::Kind::Isolator, "Passive", "Loss & lines",
          "Isolator: low forward loss, high reverse isolation"}, &makeBlock<IsolatorBlock>},
        {{FilterBlock::kTypeName, Block::Kind::Filter, "Passive", "Filters",
          "Low-pass, high-pass, band-pass or band-stop filter"}, &makeBlock<FilterBlock>},
        {{DiplexerBlock::kTypeName, Block::Kind::Diplexer, "Passive", "Filters",
          "Diplexer: splits a signal into a low band and a high band"}, &makeBlock<DiplexerBlock>},
        {{SplitterBlock::kTypeName, Block::Kind::Splitter, "Passive", "Splitting",
          "N-way power splitter"}, &makeBlock<SplitterBlock>},
        {{CombinerBlock::kTypeName, Block::Kind::Combiner, "Passive", "Splitting",
          "N-way power combiner"}, &makeBlock<CombinerBlock>},
        {{CouplerBlock::kTypeName, Block::Kind::Coupler, "Passive", "Splitting",
          "Directional coupler: through and coupled outputs"}, &makeBlock<CouplerBlock>},

        {{MixerBlock::kTypeName, Block::Kind::Mixer, "Radio", "Frequency conversion",
          "Mixer with local oscillator: down- or up-conversion"}, &makeBlock<MixerBlock>},
        {{AntennaBlock::kTypeName, Block::Kind::Antenna, "Radio", "Antennas",
          "Antenna with gain (transmit or receive)"}, &makeBlock<AntennaBlock>},
        {{PathLossBlock::kTypeName, Block::Kind::PathLoss, "Radio", "Propagation",
          "Radio channel: free space, two-ray, log-distance, Hata, COST 231, 3GPP 38.901"}, &makeBlock<PathLossBlock>},

        {{ScopeBlock::kTypeName, Block::Kind::Scope, "Instruments", "Analyzers",
          "Spectrum probe: connect to any output; channel power, ACLR, markers"}, &makeBlock<ScopeBlock>},
        {{NetworkAnalyzerBlock::kTypeName, Block::Kind::Analyzer, "Instruments", "Analyzers",
          "Network analyzer: S-parameters of the device between its two ports"}, &makeBlock<NetworkAnalyzerBlock>},
    };
    return entries;
}

}  // namespace

const std::vector<CatalogEntry>& catalog() {
    static const std::vector<CatalogEntry> list = [] {
        std::vector<CatalogEntry> v;
        for (const Entry& e : registry()) v.push_back(e.info);
        return v;
    }();
    return list;
}

QStringList typeNames() {
    QStringList names;
    for (const Entry& e : registry()) names << e.info.typeName;
    return names;
}

std::unique_ptr<Block> create(const QString& typeName, int id) {
    for (const Entry& e : registry()) {
        if (e.info.typeName == typeName) {
            auto block = e.make(id);
            block->setName(QString("%1 %2").arg(typeName).arg(id));
            // Every block with an input accepts a Touchstone file, except the analyzer: it is the instrument that
            // measures the S-parameters, so it has none of its own.
            if (block->hasInput() && block->kind() != Block::Kind::Analyzer) block->enableSParameterFile();
            return block;
        }
    }
    return nullptr;
}

}  // namespace rf::BlockFactory
