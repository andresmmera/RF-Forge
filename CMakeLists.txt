cmake_minimum_required(VERSION 3.16)
project(RF-Forge VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets)

# ---------------------------------------------------------------------------
# rfcore: simulation engine (DSP + block models + circuit + simulator).
# Depends on QtCore only, so it can be unit-tested without a GUI.
# ---------------------------------------------------------------------------
add_library(rfcore STATIC
    src/dsp/Fft.cpp
    src/dsp/Spectrum.cpp
    src/dsp/OfdmGenerator.cpp
    src/dsp/AmplifierModel.cpp
    src/dsp/ChannelMeasurement.cpp
    src/dsp/Evm.cpp
    src/dsp/FrequencyResponse.cpp
    src/dsp/Noise.cpp
    src/dsp/PhaseNoise.cpp
    src/dsp/FilterPrototype.cpp
    src/dsp/Resample.cpp
    src/dsp/Touchstone.cpp
    src/core/Block.cpp
    src/core/BlockFactory.cpp
    src/core/Circuit.cpp
    src/core/Simulator.cpp
    src/core/Project.cpp
    src/core/NetworkAnalysis.cpp
    src/core/NoiseAnalysis.cpp
    src/core/InterceptAnalysis.cpp
    src/core/EvmAnalysis.cpp
    src/core/ParameterSweep.cpp
    src/core/CascadeAnalysis.cpp
    src/core/CircuitSolver.cpp
    src/blocks/SourceBlock.cpp
    src/blocks/CellBlock.cpp
    src/blocks/CircuitElements.cpp
    src/blocks/AmplifierBlock.cpp
    src/blocks/AttenuatorBlock.cpp
    src/blocks/FilterBlock.cpp
    src/blocks/ScopeBlock.cpp
    src/blocks/LineBlock.cpp
    src/blocks/TiltBlock.cpp
    src/blocks/SplitterBlock.cpp
    src/blocks/CombinerBlock.cpp
    src/blocks/CouplerBlock.cpp
    src/blocks/DiplexerBlock.cpp
    src/blocks/IsolatorBlock.cpp
    src/blocks/MixerBlock.cpp
    src/blocks/QuadratureMixerBlock.cpp
    src/blocks/IqCombinerBlock.cpp
    src/blocks/AntennaBlock.cpp
    src/blocks/PathLossBlock.cpp
    src/blocks/AdcBlock.cpp
    src/blocks/NetworkAnalyzerBlock.cpp
    src/blocks/NoiseFigureAnalyzerBlock.cpp
    src/blocks/InterceptMeterBlock.cpp
)
target_include_directories(rfcore PUBLIC src)
target_link_libraries(rfcore PUBLIC Qt6::Core)

# ---------------------------------------------------------------------------
# GUI application: schematic editor + spectrum plot.
# ---------------------------------------------------------------------------
add_library(rfgui OBJECT
    src/gui/MainWindow.cpp
    src/gui/Platform.cpp
    src/gui/SchematicScene.cpp
    src/gui/BlockItem.cpp
    src/gui/WireItem.cpp
    src/gui/ProjectTree.cpp
    src/gui/PropertyEditor.cpp
    src/gui/SpectrumPlot.cpp
    src/gui/MarkerPanel.cpp
    src/gui/ChannelPanel.cpp
    src/gui/ConstellationPlot.cpp
    src/gui/SmithChart.cpp
    src/gui/SParamView.cpp
    src/gui/NoiseView.cpp
    src/gui/InterceptView.cpp
    src/gui/BlockSymbols.cpp
    src/gui/Ribbon.cpp
    src/gui/SchematicView.cpp
    src/gui/SheetDialog.cpp
    src/gui/CascadePanel.cpp
    src/gui/ExampleBrowser.cpp
    src/gui/GraphItem.cpp
    src/gui/MarkdownDialog.cpp
    src/gui/NoteItem.cpp
    src/gui/SheetItem.cpp
    src/gui/InstrumentDisplay.cpp
    src/gui/ScaleBar.cpp
    src/gui/SpectrumDisplay.cpp
    src/gui/SweepWindow.cpp
)
target_link_libraries(rfgui PUBLIC rfcore Qt6::Widgets)
target_compile_definitions(rfgui PRIVATE RFSIM_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
# resources.qrc goes in each program, not in rfgui: Visual Studio cannot find the compiled resources of an object library.
if(EMSCRIPTEN)  # web version: Qt adds what the browser needs (see README.md)
    qt_add_executable(RF-Forge src/main.cpp resources.qrc)
else()
    add_executable(RF-Forge src/main.cpp resources.qrc)
endif()
target_link_libraries(RF-Forge PRIVATE rfgui)

# ---------------------------------------------------------------------------
# Unit tests (plain executables, run with `ctest`).
# ---------------------------------------------------------------------------
enable_testing()
add_executable(test_models tests/test_models.cpp)
target_link_libraries(test_models PRIVATE rfcore)
target_compile_definitions(test_models PRIVATE EXAMPLES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/examples")
add_test(NAME models COMMAND test_models)
add_executable(test_circuits tests/test_circuits.cpp)
target_link_libraries(test_circuits PRIVATE rfcore)
add_test(NAME circuits COMMAND test_circuits)
add_executable(test_displays tests/test_displays.cpp resources.qrc)
target_link_libraries(test_displays PRIVATE rfgui)
target_compile_definitions(test_displays PRIVATE EXAMPLES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/examples")
add_test(NAME displays COMMAND test_displays)
set_tests_properties(displays PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
if(WIN32)  # the offscreen platform does not look for the system fonts by itself
    set_tests_properties(displays PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_FONTDIR=C:/Windows/Fonts")
endif()

# ---------------------------------------------------------------------------
# Example generator: rebuilds the projects in examples/ (run by hand).
#   ./build/make_examples examples
# ---------------------------------------------------------------------------
add_executable(make_examples tools/make_examples.cpp)
target_link_libraries(make_examples PRIVATE rfcore)
add_executable(dump_blocks tools/dump_blocks.cpp)
target_link_libraries(dump_blocks PRIVATE rfcore)

# ---------------------------------------------------------------------------
# API documentation (needs Doxygen):  cmake --build build --target doc
# ---------------------------------------------------------------------------
find_package(Doxygen QUIET)
if(DOXYGEN_FOUND)
    add_custom_target(doc
        COMMAND ${DOXYGEN_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/docs/Doxyfile
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        COMMENT "Generating the API documentation with Doxygen")
endif()
