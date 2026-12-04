cmake_minimum_required(VERSION 3.22)

project(KruppaSoundAnalisis VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(KSA_BUILD_PLUGIN "Compilar el plugin VST3 (requiere descargar JUCE)" ON)
option(KSA_BUILD_TESTS  "Compilar las pruebas del motor de analisis (sin JUCE)" ON)
option(KSA_COPY_AFTER_BUILD "Copiar el VST3 a la carpeta del sistema tras compilar (requiere permisos de administrador en Windows)" OFF)

# ---------------------------------------------------------------------------
# Pruebas del motor de analisis (no dependen de JUCE)
# ---------------------------------------------------------------------------
if (KSA_BUILD_TESTS)
    enable_testing()
    add_executable(ksa_tests Tests/test_loudness.cpp)
    target_include_directories(ksa_tests PRIVATE Source)
    if (MSVC)
        target_compile_options(ksa_tests PRIVATE /utf-8 /W4)
    else()
        target_compile_options(ksa_tests PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME loudness_engine COMMAND ksa_tests)
endif()

# ---------------------------------------------------------------------------
# Plugin VST3
# ---------------------------------------------------------------------------
if (KSA_BUILD_PLUGIN)
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.9
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)

    if (KSA_COPY_AFTER_BUILD)
        set(KSA_COPY TRUE)
    else()
        set(KSA_COPY FALSE)
    endif()

    juce_add_plugin(KruppaSoundAnalisis
        COMPANY_NAME "Kruppa"
        PLUGIN_MANUFACTURER_CODE Krpa
        PLUGIN_CODE Ksa1
        FORMATS VST3
        PRODUCT_NAME "Kruppa Sound Analisis"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        VST3_CATEGORIES Analyzer Fx
        COPY_PLUGIN_AFTER_BUILD ${KSA_COPY})

    target_sources(KruppaSoundAnalisis PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/Analysis/KWeighting.h
        Source/Analysis/TruePeak.h
        Source/Analysis/LoudnessMeter.h)

    target_include_directories(KruppaSoundAnalisis PRIVATE Source)

    target_compile_definitions(KruppaSoundAnalisis PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

    target_link_libraries(KruppaSoundAnalisis
        PRIVATE
            juce::juce_audio_utils
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    if (MSVC)
        target_compile_options(KruppaSoundAnalisis PRIVATE /utf-8)
    endif()
endif()
