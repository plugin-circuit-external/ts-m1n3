# TS-M1N3 as a WCLAP, see circuit-forge/cmake/circuit-forge.cmake for the two configurations.
# Submodules: modules/{chowdsp_utils,json,libsamplerate,RTNeural} and RTNeural's own modules/xsimd.
cmake_minimum_required(VERSION 3.25)
project(ts-m1n3-wclap VERSION 1.2.0 LANGUAGES C CXX ASM)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CIRCUIT_FORGE "${CMAKE_CURRENT_LIST_DIR}/../../circuit-forge" CACHE PATH "circuit-forge checkout")

set(CIRCUIT_FORGE_JUCE_DEFINITIONS
    JucePlugin_Name="TS-M1N3" JucePlugin_Desc="TS-M1N3" JucePlugin_Manufacturer="GuitarML"
    JucePlugin_VersionString="${PROJECT_VERSION}" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=0
    JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_EditorRequiresKeyboardFocus=0)
include("${CIRCUIT_FORGE}/cmake/circuit-forge-juce.cmake")

set(ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
set(MODULES "${ROOT}/modules")
set(BUNDLE "${CMAKE_BINARY_DIR}/ts-m1n3.wclap")

# xsimd 8 has no WebAssembly, but SSE. Emscripten has these intrinsics on WebAssembly's 128 bit, as plain headers that
# wasi-sdk's clang takes as well.
set(SSE "${CIRCUIT_FORGE_ROOT}/.toolchains/emsdk-7.0.0/upstream/emscripten/system/include/compat")
foreach(header xmmintrin emmintrin pmmintrin tmmintrin smmintrin)
    file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/sse/${header}.h" CONTENT "#include \"${SSE}/${header}.h\"\n")
endforeach()

add_library(samplerate STATIC "${MODULES}/libsamplerate/src/samplerate.c" "${MODULES}/libsamplerate/src/src_linear.c"
    "${MODULES}/libsamplerate/src/src_sinc.c" "${MODULES}/libsamplerate/src/src_zoh.c")
target_include_directories(samplerate PUBLIC "${MODULES}/libsamplerate/include")
target_compile_definitions(samplerate PRIVATE PACKAGE="libsamplerate" VERSION="0.2.2" HAVE_STDBOOL_H=1 CPU_IS_LITTLE_ENDIAN=1
    ENABLE_SINC_FAST_CONVERTER=1 ENABLE_SINC_MEDIUM_CONVERTER=1 ENABLE_SINC_BEST_CONVERTER=1)
target_compile_options(samplerate PRIVATE ${CIRCUIT_FORGE_COMPILE_OPTIONS} -w)

set(SOURCES resampling.cpp)
foreach(name PluginProcessor RTNeuralLSTM)
    list(APPEND SOURCES "${ROOT}/Source/${name}.cpp")
endforeach()
set(MODELS)
foreach(name model_ts9_48k_cond2)
    list(APPEND MODEL_FILES "${ROOT}/models/${name}.json")
endforeach()

if(CIRCUIT_FORGE_VARIANT STREQUAL "editor")
    set(FONTS "${CIRCUIT_FORGE}/.toolchains/fonts/DejaVuSans.ttf" "${CIRCUIT_FORGE}/.toolchains/fonts/DejaVuSans-Bold.ttf")
    circuit_forge_binary_data(WEB_FONTS WebFonts ${FONTS})
    set(PICTURES)
    foreach(name footswitch_down.png footswitch_up.png knob2.png led_red_off.png led_red_on.png ts_background_black.jpg)
        list(APPEND PICTURES "${ROOT}/resources/${name}")
    endforeach()
    circuit_forge_binary_data(BINARY_DATA BinaryData ${MODEL_FILES} ${PICTURES})
    add_executable(ts_m1n3_editor editor.cpp ${SOURCES} "${ROOT}/Source/PluginEditor.cpp" "${ROOT}/Source/myLookAndFeel.cpp" ${WEB_FONTS} ${BINARY_DATA})
    set(TARGET ts_m1n3_editor)
else()
    circuit_forge_binary_data(BINARY_DATA BinaryData ${MODEL_FILES})
    add_executable(ts_m1n3_module module.cpp "${CIRCUIT_FORGE}/modules/wclap_juce/plugin.cpp" ${SOURCES} ${BINARY_DATA})
    target_compile_definitions(ts_m1n3_module PRIVATE TSM1N3_HEADLESS=1)
    set(TARGET ts_m1n3_module)
endif()
target_include_directories(${TARGET} PRIVATE . shim/Source "${CMAKE_BINARY_DIR}/sse" "${CMAKE_CURRENT_BINARY_DIR}/generated" "${ROOT}/Source"
    "${MODULES}/chowdsp_utils/modules" "${MODULES}/json/include" "${MODULES}/RTNeural" "${MODULES}/RTNeural/modules/xsimd/include")
target_compile_definitions(${TARGET} PRIVATE __SSE__=1 __SSE2__=1 __SSE3__=1 __SSSE3__=1 __SSE4_1__=1
    CHOWDSP_USE_LIBSAMPLERATE=1 RTNEURAL_DEFAULT_ALIGNMENT=16 RTNEURAL_USE_XSIMD=1)
target_compile_options(${TARGET} PRIVATE -w)
target_link_libraries(${TARGET} PRIVATE circuit_forge_juce samplerate)

if(CIRCUIT_FORGE_VARIANT STREQUAL "editor")
    circuit_forge_editor(${TARGET} BUNDLE "${BUNDLE}" PAGE "${CMAKE_CURRENT_LIST_DIR}/index.html")
else()
    circuit_forge_module(${TARGET} BUNDLE "${BUNDLE}")
endif()
