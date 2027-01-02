#include "core/BlockFactory.h"

#include "blocks/AdcBlock.h"
#include "blocks/AmplifierBlock.h"
#include "blocks/AntennaBlock.h"
#include "blocks/AttenuatorBlock.h"
#include "blocks/CellBlock.h"
#include "blocks/CircuitElements.h"
#include "blocks/CombinerBlock.h"
#include "blocks/CouplerBlock.h"
#include "blocks/DiplexerBlock.h"
#include "blocks/FilterBlock.h"
#include "blocks/IqCombinerBlock.h"
#include "blocks/IsolatorBlock.h"
#include "blocks/LineBlock.h"
#include "blocks/MixerBlock.h"
#include "blocks/NetworkAnalyzerBlock.h"
#include "blocks/InterceptMeterBlock.h"
#include "blocks/NoiseFigureAnalyzerBlock.h"
#include "blocks/PathLossBlock.h"
#include "blocks/QuadratureMixerBlock.h"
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

/// Entry of a circuit-level element.
template <class T>
Entry element(Block::Kind kind, const char* tab, const char* group, const char* tooltip) {
    return {{T::kTypeName, kind, tab, group, tooltip, CellLevel::Circuit}, &makeBlock<T>};
}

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
        {{QuadratureMixerBlock::kTypeName, Block::Kind::QuadratureMixer, "Radio", "Frequency conversion",
          "Quadrature (I/Q) down-converter for zero-IF receivers: I and Q outputs, imbalance, DC offset, IP2"}, &makeBlock<QuadratureMixerBlock>},
        {{IqCombinerBlock::kTypeName, Block::Kind::IqCombiner, "Radio", "Frequency conversion",
          "Reads I and Q as one complex signal, I + jQ, as the digital part of a receiver does"}, &makeBlock<IqCombinerBlock>},
        {{AntennaBlock::kTypeName, Block::Kind::Antenna, "Radio", "Antennas",
          "Antenna with gain (transmit or receive)"}, &makeBlock<AntennaBlock>},
        {{PathLossBlock::kTypeName, Block::Kind::PathLoss, "Radio", "Propagation",
          "Radio channel: free space, two-ray, log-distance, Hata, COST 231, 3GPP 38.901"}, &makeBlock<PathLossBlock>},

        {{ScopeBlock::kTypeName, Block::Kind::Scope, "Instruments", "Analyzers",
          "Spectrum probe: connect to any output; channel power, ACLR, markers"}, &makeBlock<ScopeBlock>},
        {{NetworkAnalyzerBlock::kTypeName, Block::Kind::Analyzer, "Instruments", "Analyzers",
          "Network analyzer: S-parameters of the device between its two ports"}, &makeBlock<NetworkAnalyzerBlock>},
        {{NoiseFigureAnalyzerBlock::kTypeName, Block::Kind::NoiseAnalyzer, "Instruments", "Analyzers",
          "Noise figure analyzer: noise figure and gain of the device between its two ports"}, &makeBlock<NoiseFigureAnalyzerBlock>},
        {{InterceptMeterBlock::kTypeName, Block::Kind::InterceptMeter, "Instruments", "Analyzers",
          "Intercept point meter: OIP2, OIP3, OIP5 and OIP7 of the device between its two ports, with two tones"}, &makeBlock<InterceptMeterBlock>},

        {{CellBlock::kTypeName, Block::Kind::Cell, "Cells", "Hierarchy",
          "Uses a circuit-level cell of this project: port 1 is the input, the other ports are outputs"}, &makeBlock<CellBlock>},

        element<ResistorElement>(Block::Kind::Resistor, "Components", "Lumped", "Resistor"),
        element<InductorElement>(Block::Kind::Inductor, "Components", "Lumped", "Inductor, ideal or with a quality factor"),
        element<CapacitorElement>(Block::Kind::Capacitor, "Components", "Lumped", "Capacitor, ideal or with a quality factor"),
        element<TransformerElement>(Block::Kind::Transformer, "Components", "Lumped", "Ideal transformer"),
        element<TransmissionLineElement>(Block::Kind::TransmissionLine, "Components", "Transmission lines",
                                         "Transmission line: impedance, electrical or physical length, loss"),
        element<StubElement>(Block::Kind::Stub, "Components", "Transmission lines", "Open or short-circuited stub"),
        element<CoupledLinesElement>(Block::Kind::CoupledLines, "Components", "Transmission lines",
                                     "Coupled lines given by their even- and odd-mode impedances"),
        element<VccsElement>(Block::Kind::Vccs, "Components", "Devices",
                             "Voltage-controlled current source, for transistor small-signal models"),
        element<SParameterFileElement>(Block::Kind::SParameterFile, "Components", "Devices",
                                       "Component described by a Touchstone file (.s1p, .s2p, ... .sNp)"),
        element<PortElement>(Block::Kind::Port, "Components", "Terminals", "Numbered port of the cell"),
        element<GroundElement>(Block::Kind::Ground, "Components", "Terminals", "Ground"),
        element<SweepElement>(Block::Kind::Analyzer, "Analysis", "Cell data",
                              "Frequency sweep of the S-parameters and the display that shows them"),
        element<NonlinearElement>(Block::Kind::Nonlinear, "Analysis", "Cell data",
                                  "OIP3, OIP2, OP1dB and noise figure of the cell when it is used in a system"),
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
            if (block->acceptsSParameterFile()) block->enableSParameterFile();
            return block;
        }
    }
    return nullptr;
}

}  // namespace rf::BlockFactory
