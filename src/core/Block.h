#pragma once
/// \file Block.h
/// \brief Base class of every schematic element.
/// \ingroup core
///
/// A block has `inputCount()` input ports and `outputCount()` output ports and
/// is described by a list of user-editable Parameter objects.
///
/// ### Adding a new block type
/// 1. Derive from Block, declare parameters in the constructor
///    (addParameter) and implement kind(), typeName(), summary() and either
///    process() (one input, one output) or processPorts() (several ports).
/// 2. Optionally override modelTwoPort() (S-parameters for the network
///    analyzer), noiseFigureDb() and stageSpec() (cascade analysis).
/// 3. Register it in BlockFactory.cpp and add its source to CMakeLists.txt.
///
/// Nothing else (GUI, file format, simulator) needs to change.

#include <memory>
#include <limits>
#include <vector>

#include <QPointF>
#include <QString>
#include <QStringList>
#include <QVector>

#include "core/Parameter.h"
#include "core/Signal.h"
#include "dsp/Touchstone.h"
#include "dsp/TwoPort.h"

namespace rf {

/// \brief Small-signal and nonlinear data of one stage, for cascade analysis.
struct StageSpec {
    double gainDb = 0.0;          ///< Small-signal power gain.
    double noiseFigureDb = 0.0;   ///< Noise figure (equals the loss for passive blocks).
    /// Output-referred third-order intercept; infinity for a linear block.
    double oip3Dbm = std::numeric_limits<double>::infinity();
    /// Output-referred 1 dB compression point; infinity for a linear block.
    double op1dBDbm = std::numeric_limits<double>::infinity();
    /// Gain of the noise density beyond gainDb: +3 dB where both sides of the LO fold onto one real
    /// output (signal and noise share half the bandwidth), -3 dB where I and Q become complex again.
    double noiseFoldingDb = 0.0;
};

class CellLibrary;

/// \brief What a cell's schematic describes, and in which cells a block may be placed.
enum class CellLevel {
    System,  ///< Signal flow between matched blocks: spectra, cascade budget, S-parameters of a path.
    Circuit  ///< Electrical network of components: S-parameters between its ports.
};

/// \brief Base class of all schematic elements (see the file description).
class Block {
public:
    /// \brief Selects the symbol and colour drawn in the schematic and ribbon.
    enum class Kind {
        Source, Amplifier, Attenuator, Filter, Scope, Line, Tilt, Analyzer, NoiseAnalyzer, InterceptMeter,
        Splitter, Combiner, Coupler, Diplexer, Isolator, Mixer, QuadratureMixer, IqCombiner,
        Antenna, PathLoss, Adc, Cell,
        // Circuit-level cells:
        Resistor, Inductor, Capacitor, TransmissionLine, Stub, CoupledLines, Transformer, Vccs,
        SParameterFile, Ground, Port, Nonlinear
    };

    explicit Block(int id) : id_(id) {}
    virtual ~Block() = default;
    Block(const Block&) = delete;
    Block& operator=(const Block&) = delete;

    // ---- Identity and layout -------------------------------------------
    /// Unique id of the block within its circuit.
    int id() const { return id_; }
    /// User-visible name (shown in the schematic and in legends).
    const QString& name() const { return name_; }
    /// Sets the user-visible name.
    void setName(const QString& name) { name_ = name; }
    /// Top-left position of the block on the sheet, in scene pixels.
    QPointF position() const { return position_; }
    /// Sets the position (kept in sync by the schematic item).
    void setPosition(const QPointF& p) { position_ = p; }
    /// Clockwise rotation of the symbol: 0, 90, 180 or 270 degrees (circuit-level elements only).
    int rotation() const { return rotation_; }
    void setRotation(int degrees) { rotation_ = ((degrees / 90 * 90) % 360 + 360) % 360; }

    // ---- Description supplied by subclasses ------------------------------
    virtual Kind kind() const = 0;
    /// Stable type name; used by BlockFactory and in saved files.
    virtual QString typeName() const = 0;
    /// One- or two-line description of the current settings, drawn inside the block.
    virtual QString summary() const = 0;
    /// Level of the cells in which the block can be placed.
    virtual CellLevel level() const { return CellLevel::System; }
    /// Whether BlockFactory offers a Touchstone file in place of the block's model. The
    /// network and noise figure analyzers and the intercept point meter have none: they are the instruments.
    virtual bool acceptsSParameterFile() const { return hasInput() && !isTwoPortInstrument(); }
    /// An instrument that measures the device between its two ports; they can be wired to inputs and to outputs.
    bool isTwoPortInstrument() const { return kind() == Kind::Analyzer || kind() == Kind::NoiseAnalyzer || kind() == Kind::InterceptMeter; }
    /// Gives the block access to the project's circuit-level cells (called when it joins a circuit).
    virtual void setCellLibrary(const CellLibrary* /*library*/) {}
    /// Updates choices that depend on the rest of the project (called before the block is edited).
    virtual void updateChoices() {}
    /// Number of input ports (0 for sources). Parameters may change it (e.g. splitter ways).
    virtual int inputCount() const { return 1; }
    /// Number of output ports.
    virtual int outputCount() const { return 1; }
    virtual QString inputName(int index) const;
    virtual QString outputName(int index) const;
    bool hasInput() const { return inputCount() > 0; }
    /// Lets a block hide parameters that do not apply to its current mode.
    virtual bool isParameterVisible(const QString& /*key*/) const { return true; }

    // ---- Time-domain execution -------------------------------------------
    /// \brief Runs the block (called by the simulator).
    ///
    /// Adds the block's thermal noise, applies a Touchstone file in place of
    /// the linear model if one is selected, then calls processPorts().
    /// \param inputs One entry per input port; nullptr for an unconnected port.
    /// \param log    Receives human-readable notes and warnings.
    /// \return One signal per output port.
    /// \throws std::exception on unrecoverable errors (reported by the simulator).
    std::vector<Signal> run(const std::vector<const Signal*>& inputs, QStringList& log) const;

    /// \brief Single-input, single-output behaviour (input is nullptr for sources).
    virtual Signal process(const Signal* input, QStringList& log) const;
    /// \brief General behaviour; the default calls process() with the first input.
    virtual std::vector<Signal> processPorts(const std::vector<const Signal*>& inputs, QStringList& log) const;

    // ---- Small-signal behaviour ----------------------------------------
    /// Whether the block has no source of noise other than its loss.
    virtual bool isPassive() const { return false; }
    /// \brief S-parameters of the path input 0 -> output 0 at an absolute frequency
    /// (from the Touchstone file if selected, else from the model).
    TwoPort twoPort(double freqHz) const { return twoPortBetween(freqHz, 0, 0); }
    /// \brief S-parameters of the path inputPort -> outputPort; other ports are
    /// assumed terminated in matched loads.
    TwoPort twoPortBetween(double freqHz, int inputPort, int outputPort) const;
    /// \brief Output frequency for a given input frequency (mixers translate it).
    virtual double translatedFrequency(double freqHz) const { return freqHz; }
    /// \brief Noise figure in dB at a centre frequency (0 for noiseless blocks).
    virtual double noiseFigureDb(double /*centerFreqHz*/) const { return 0.0; }
    /// \brief Noise figure used to inject noise in the time-domain run. Equals
    /// noiseFigureDb() unless a block handles its noise itself (antenna, path loss).
    virtual double injectedNoiseFigureDb(double centerFreqHz) const { return noiseFigureDb(centerFreqHz); }
    /// \brief Noise figure of the path inputPort -> outputPort as an instrument with matched ports measures it
    /// (other ports end in matched loads at 290 K). A passive block at 290 K gives out as much noise as it
    /// receives, so its noise figure is its loss at that frequency, also outside the passband of a filter.
    virtual double measuredNoiseFigureDb(double freqHz, int inputPort, int outputPort) const;
    /// \brief Data for the cascade (Friis) analysis; the default derives the
    /// gain from twoPortBetween() and the noise figure from noiseFigureDb().
    virtual StageSpec stageSpec(double centerFreqHz) const;

    // ---- Parameters ----------------------------------------------------
    /// All parameters in editing order.
    const QVector<Parameter>& parameters() const { return parameters_; }
    /// Returns false if no parameter with this key exists.
    bool setParameter(const QString& key, const QVariant& value);
    /// Numeric parameter lookup. Throws std::logic_error for unknown keys.
    double number(const QString& key) const;
    /// Text parameter lookup (Choice / FilePath). Throws for unknown keys.
    QString text(const QString& key) const;
    bool hasParameter(const QString& key) const;
    /// Whether the property editor shows a parameter (adds the S-parameter file rule).
    bool shouldShowParameter(const QString& key) const;

    /// \brief Adds the "S-parameters: built-in model / Touchstone file" parameters.
    /// Called by BlockFactory for every block that has an input.
    void enableSParameterFile();
    /// True if a Touchstone file is selected and a path is set.
    bool usesSParameterFile() const;

    /// \brief Directory against which relative S-parameter file paths are resolved
    /// (the main window sets it to the project file's folder).
    static void setDataDirectory(const QString& directory);

protected:
    void addParameter(const Parameter& p) { parameters_.append(p); }
    void setChoices(const QString& key, const QStringList& choices);

    /// \brief Built-in S-parameter model of input 0 -> output 0. Default: throws.
    virtual TwoPort modelTwoPort(double freqHz) const;
    /// \brief Model for a specific port pair; the default ignores the ports.
    virtual TwoPort modelTwoPortBetween(double freqHz, int inputPort, int outputPort) const;
    /// \brief True for nonlinear / translating blocks that use the file themselves
    /// (through shapeByFile()) instead of having the whole block replaced by it.
    virtual bool handlesSParameterFile() const { return false; }

    /// \brief The parsed Touchstone file (cached; reloaded when the path changes).
    const Touchstone& touchstone() const;
    /// \brief Applies the file's |S21| shape (relative to its value at the
    /// reference frequency) and returns its gain there, for nonlinear blocks.
    Signal shapeByFile(const Signal& input, double* gainDbAtReference) const;
    /// \brief Adds the thermal noise of a passive path with power transmission t.
    void addPassiveNoise(Signal& output, const Signal& input, double transmission, unsigned salt) const;

private:
    const Parameter& require(const QString& key) const;

    int id_;
    QString name_;
    QPointF position_;
    int rotation_ = 0;
    QVector<Parameter> parameters_;
    mutable std::shared_ptr<const Touchstone> touchstone_;
    mutable QString touchstonePath_;
};

}  // namespace rf
