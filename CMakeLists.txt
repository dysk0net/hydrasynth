cmake_minimum_required(VERSION 3.25)
project(hydrasynth VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# The plugin is a shared library, so everything linked into it must be PIC.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if (WIN32)
    # clang-cl (or MinGW for tests); the C runtime is linked in, so no redistributable is needed.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    add_compile_definitions(NOMINMAX _WIN32_WINNT=0x0A00)
endif()
if (MSVC)
    set(HYDRA_WARNINGS /W3)
else()
    set(HYDRA_WARNINGS -Wall -Wextra)
endif()
if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

# Dynarmic (vendored, patched: see patches/). Only the A32 frontend is needed.
set(DYNARMIC_FRONTENDS "A32" CACHE STRING "" FORCE)
set(DYNARMIC_TESTS OFF CACHE BOOL "" FORCE)
set(DYNARMIC_WARNINGS_AS_ERRORS OFF CACHE BOOL "" FORCE)
set(DYNARMIC_USE_BUNDLED_EXTERNALS ON CACHE BOOL "" FORCE)
# Dynarmic's public headers include Boost, which it does not pass on to users.
if (Boost_INCLUDE_DIR)
    include_directories(SYSTEM ${Boost_INCLUDE_DIR})
endif()
add_subdirectory(external/dynarmic EXCLUDE_FROM_ALL)

add_library(hydra_core STATIC
    src/a5_peripherals.cpp
    src/a5pack.cpp
    src/bus.cpp
    src/arm_system.cpp
    src/cp15.cpp
    src/cortex_m3.cpp
    src/cpu.cpp
    src/dsp_block.cpp
    src/dsp_core.cpp
    src/dsp_jit.cpp
    src/effects_rack.cpp
    src/emulator.cpp
    src/fx_dsp.cpp
    src/i2c.cpp
    src/machine.cpp
    src/nor_flash.cpp
    src/front_panel.cpp
    src/oled.cpp
    src/panel_mcu.cpp
    src/patch_bank.cpp
    src/spi.cpp
    src/stm32.cpp
    src/sysex.cpp
    src/threads.cpp
    src/tone_generator.cpp
    src/wave_rom.cpp
)
target_include_directories(hydra_core PUBLIC src)
target_link_libraries(hydra_core PUBLIC dynarmic merry::mcl PRIVATE xbyak::xbyak)
# Same Xbyak configuration as Dynarmic: its inline functions are shared (ODR).
target_compile_definitions(hydra_core PRIVATE XBYAK_STRICT_CHECK_MEM_REG_SIZE=0)
target_compile_options(hydra_core PRIVATE ${HYDRA_WARNINGS})

if (NOT WIN32)  # uses POSIX signals for sampling
    add_executable(hydraboot tools/hydraboot.cpp)
    target_link_libraries(hydraboot PRIVATE hydra_core)
    target_compile_options(hydraboot PRIVATE ${HYDRA_WARNINGS})
endif()

add_executable(armdis tools/armdis.cpp)
target_link_libraries(armdis PRIVATE hydra_core)

add_executable(dsptest tools/dsptest.cpp)
target_link_libraries(dsptest PRIVATE hydra_core)
target_compile_options(dsptest PRIVATE ${HYDRA_WARNINGS})

add_executable(waverom tools/waverom.cpp)
target_link_libraries(waverom PRIVATE hydra_core)

add_executable(panelboot tools/panelboot.cpp)
target_link_libraries(panelboot PRIVATE hydra_core)
target_compile_options(panelboot PRIVATE ${HYDRA_WARNINGS})

add_executable(randomtest EXCLUDE_FROM_ALL tools/randomtest.cpp)
target_link_libraries(randomtest PRIVATE hydra_core)

add_executable(emurun tools/emurun.cpp)
target_link_libraries(emurun PRIVATE hydra_core)
target_compile_options(emurun PRIVATE ${HYDRA_WARNINGS})

# The plugin (needs JUCE in external/JUCE: scripts/fetch-deps.sh).
option(HYDRA_BUILD_PLUGIN "Build the VST3/LV2/standalone plugin" ON)
if (HYDRA_BUILD_PLUGIN AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/external/JUCE/CMakeLists.txt)
    add_subdirectory(external/JUCE EXCLUDE_FROM_ALL)
    if (WIN32)
        set(HYDRA_FORMATS VST3 Standalone)
    else()
        set(HYDRA_FORMATS VST3 LV2 Standalone)
    endif()
    juce_add_plugin(hydrasynth
        PRODUCT_NAME "hydrasynth"
        COMPANY_NAME "byte"
        PLUGIN_MANUFACTURER_CODE Byte
        PLUGIN_CODE Hsyn
        FORMATS ${HYDRA_FORMATS}
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        VST3_CATEGORIES Instrument Synth
        LV2URI "urn:byte:hydrasynth"
        COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources(hydrasynth PRIVATE
        plugin/HydraProcessor.cpp
        plugin/HydraEditor.cpp
        plugin/PanelView.cpp
        plugin/PatchBrowser.cpp)
    target_include_directories(hydrasynth PRIVATE plugin)
    target_compile_definitions(hydrasynth PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(hydrasynth
        PRIVATE hydra_core juce::juce_audio_utils
        PUBLIC juce::juce_recommended_config_flags)
    target_compile_options(hydrasynth PRIVATE ${HYDRA_WARNINGS})

    # Headless host that loads the built VST3 (tools/plugintest.cpp).
    juce_add_console_app(plugintest PRODUCT_NAME "plugintest")
    target_sources(plugintest PRIVATE tools/plugintest.cpp)
    target_compile_definitions(plugintest PRIVATE
        JUCE_PLUGINHOST_VST3=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(plugintest PRIVATE hydra_core juce::juce_audio_processors juce::juce_audio_formats
        juce::juce_recommended_config_flags)
endif()


add_executable(dsp_start_race tools/dsp_start_race.cpp)
target_link_libraries(dsp_start_race PRIVATE hydra_core)
