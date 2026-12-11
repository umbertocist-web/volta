cmake_minimum_required(VERSION 3.24)

project(Volta VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Su macOS crea un'app che gira sia su Mac Intel che Apple Silicon
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
endif()
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Versione minima di macOS")

include(FetchContent)

# ---------------------------------------------------------------------------
# JUCE (framework audio): scaricato automaticamente alla prima compilazione.
# Per usare una copia locale: -DVOLTA_JUCE_DIR=/percorso/JUCE
# ---------------------------------------------------------------------------
set(VOLTA_JUCE_DIR "" CACHE PATH "Copia locale di JUCE (opzionale)")
if(VOLTA_JUCE_DIR)
    add_subdirectory(${VOLTA_JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        9.0.7
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(juce)
endif()

# ---------------------------------------------------------------------------
# Neural Amp Modeler core (motore dei profili .nam), con Eigen e nlohmann/json.
# Per usare copie locali: -DVOLTA_NAM_DIR=... e -DVOLTA_EIGEN_DIR=...
# ---------------------------------------------------------------------------
set(VOLTA_NAM_DIR "" CACHE PATH "Copia locale di NeuralAmpModelerCore (opzionale)")
set(VOLTA_EIGEN_DIR "" CACHE PATH "Cartella di Eigen (opzionale, default: quella inclusa in NAM)")
if(NOT VOLTA_NAM_DIR)
    FetchContent_Declare(nam
        GIT_REPOSITORY https://github.com/sdatkinson/NeuralAmpModelerCore.git
        GIT_TAG        v0.6.2
        GIT_SHALLOW    ON
        GIT_SUBMODULES "Dependencies/eigen"
        SOURCE_SUBDIR  "__non_compilare_i_tool_di_nam__")
    FetchContent_MakeAvailable(nam)
    set(VOLTA_NAM_DIR ${nam_SOURCE_DIR})
endif()
if(NOT VOLTA_EIGEN_DIR)
    set(VOLTA_EIGEN_DIR ${VOLTA_NAM_DIR}/Dependencies/eigen)
endif()

file(GLOB NAM_SOURCES ${VOLTA_NAM_DIR}/NAM/*.cpp ${VOLTA_NAM_DIR}/NAM/*/*.cpp)
add_library(nam_core STATIC ${NAM_SOURCES})
target_include_directories(nam_core PUBLIC ${VOLTA_NAM_DIR} ${VOLTA_NAM_DIR}/Dependencies/nlohmann)
target_include_directories(nam_core SYSTEM PUBLIC ${VOLTA_EIGEN_DIR})
target_compile_definitions(nam_core PUBLIC NAM_SAMPLE_FLOAT NAM_ENABLE_A2_FAST)
set_target_properties(nam_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_definitions(nam_core PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN _USE_MATH_DEFINES)
    target_compile_options(nam_core PRIVATE /bigobj "$<$<CONFIG:Release>:/O2>")
else()
    target_compile_options(nam_core PRIVATE "$<$<CONFIG:Release>:-O3>")
endif()

# ---------------------------------------------------------------------------
# L'app Volta (Standalone)
# ---------------------------------------------------------------------------
juce_add_plugin(Volta
    COMPANY_NAME                  "Volta"
    PRODUCT_NAME                  "Volta"
    BUNDLE_ID                     "com.volta.ampsim"
    PLUGIN_MANUFACTURER_CODE      Vlta
    PLUGIN_CODE                   Vlt1
    FORMATS                       Standalone
    IS_SYNTH                      FALSE
    NEEDS_MIDI_INPUT              FALSE
    NEEDS_MIDI_OUTPUT             FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT    "Volta ha bisogno dell'ingresso audio per ricevere il segnale della chitarra.")

target_sources(Volta PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/StandaloneApp.cpp
    Source/dsp/AmpStage.cpp
    Source/ui/VoltaLookAndFeel.cpp
    Source/ui/AmpPanel.cpp
    Source/ui/Pedalboard.cpp)

target_include_directories(Volta PRIVATE Source)

target_compile_definitions(Volta PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_STANDALONE_FILTER_WINDOW_USE_KIOSK_MODE=0
    JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)

if(MSVC)
    target_compile_options(Volta PUBLIC /utf-8)   # i testi in italiano con accenti
endif()

target_link_libraries(Volta
    PRIVATE
        "$<LINK_LIBRARY:WHOLE_ARCHIVE,nam_core>"   # include tutti i tipi di rete NAM (si registrano da soli)
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Test automatico (facoltativo): cmake -DVOLTA_BUILD_TESTS=ON
# ---------------------------------------------------------------------------
option(VOLTA_BUILD_TESTS "Compila anche il test automatico" OFF)
if(VOLTA_BUILD_TESTS)
    juce_add_console_app(VoltaRenderTest PRODUCT_NAME "VoltaRenderTest")
    target_sources(VoltaRenderTest PRIVATE Tests/RenderTest.cpp)
    target_include_directories(VoltaRenderTest PRIVATE Source)
    target_compile_definitions(VoltaRenderTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(VoltaRenderTest PRIVATE Volta juce::juce_audio_formats juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()
