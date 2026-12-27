cmake_minimum_required(VERSION 3.20)
project(Nioh1StatCaps LANGUAGES CXX)

include(CTest)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Nioh1StatCaps requires Windows x64.")
endif()

set(NIOH_UI_FRAMEWORK_INCLUDE_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/../Nioh1UiFramework/include"
    CACHE PATH "Directory of Nioh1UiFrameworkApi.h (read-only)")
if(NOT EXISTS "${NIOH_UI_FRAMEWORK_INCLUDE_DIR}/Nioh1UiFrameworkApi.h")
    message(FATAL_ERROR "Nioh1UiFrameworkApi.h not found in '${NIOH_UI_FRAMEWORK_INCLUDE_DIR}'.")
endif()

function(statcaps_configure target)
    target_compile_features(${target} PRIVATE cxx_std_17)
    target_compile_definitions(${target} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
    endif()
endfunction()

# Game-independent capture rules, report format and cap calculation.
add_library(StatCapsCore STATIC
    src/caps/CapCurve.cpp
    src/caps/EffectCatalog.cpp
    src/diagnostic/CaptureReport.cpp
    src/diagnostic/LevelUpCapture.cpp
    src/diagnostic/MenuPanes.cpp
    src/diagnostic/PanelTexts.cpp
    src/diagnostic/PaneRecorder.cpp)
target_include_directories(StatCapsCore PUBLIC src)
statcaps_configure(StatCapsCore)

# Icons and their placement. Only needs the framework's C header.
add_library(StatCapsOverlay STATIC
    src/overlay/ColumnSpacer.cpp
    src/overlay/ConfirmedStats.cpp
    src/overlay/IconRaster.cpp
    src/overlay/IconSettings.cpp
    src/overlay/IndicatorLayout.cpp
    src/overlay/IndicatorOverlay.cpp
    src/overlay/MenuDimmer.cpp
    src/overlay/NumberColors.cpp)
target_include_directories(StatCapsOverlay PUBLIC "${NIOH_UI_FRAMEWORK_INCLUDE_DIR}")
target_link_libraries(StatCapsOverlay PUBLIC StatCapsCore)
statcaps_configure(StatCapsOverlay)

# Windows access shared by the DLL and its tests.
add_library(StatCapsNative STATIC
    native/HostIdentity.cpp
    native/ProcessColumnWriter.cpp
    native/ProcessMemoryReader.cpp
    native/ProcessTextColorWriter.cpp)
target_include_directories(StatCapsNative PUBLIC native)
target_link_libraries(StatCapsNative PUBLIC StatCapsCore bcrypt)
statcaps_configure(StatCapsNative)

# The mod. It finds Nioh1UiFramework.dll at run time.
add_library(Nioh1StatCaps MODULE native/OverlayModule.cpp)
target_link_libraries(Nioh1StatCaps PRIVATE StatCapsNative StatCapsOverlay)
statcaps_configure(Nioh1StatCaps)
configure_file(config/Nioh1StatCaps.ini Nioh1StatCaps.ini COPYONLY)

# Read-only diagnostic. Not part of the mod.
add_library(Nioh1StatCapsDiagnostic MODULE native/DiagnosticModule.cpp)
target_link_libraries(Nioh1StatCapsDiagnostic PRIVATE StatCapsNative)
statcaps_configure(Nioh1StatCapsDiagnostic)

if(BUILD_TESTING)
    # Local aids. They need a captured table, so they are not part of CTest.
    add_executable(CapReport tools/CapReport.cpp)
    target_link_libraries(CapReport PRIVATE StatCapsCore)
    statcaps_configure(CapReport)

    add_executable(OverlayPreview tools/OverlayPreview.cpp)
    target_include_directories(OverlayPreview PRIVATE tests)
    target_link_libraries(OverlayPreview PRIVATE StatCapsOverlay)
    statcaps_configure(OverlayPreview)

    add_executable(IndicatorOverlayTest tests/IndicatorOverlayTest.cpp)
    target_link_libraries(IndicatorOverlayTest PRIVATE StatCapsOverlay)
    statcaps_configure(IndicatorOverlayTest)
    add_test(NAME IndicatorOverlayTest COMMAND IndicatorOverlayTest
        "${CMAKE_CURRENT_SOURCE_DIR}/config/Nioh1StatCaps.ini")

    add_executable(NumberColorsTest tests/NumberColorsTest.cpp)
    target_link_libraries(NumberColorsTest PRIVATE StatCapsOverlay)
    statcaps_configure(NumberColorsTest)
    add_test(NAME NumberColorsTest COMMAND NumberColorsTest)

    add_executable(ColumnSpacerTest tests/ColumnSpacerTest.cpp)
    target_link_libraries(ColumnSpacerTest PRIVATE StatCapsOverlay)
    statcaps_configure(ColumnSpacerTest)
    add_test(NAME ColumnSpacerTest COMMAND ColumnSpacerTest)

    add_executable(CapCurveTest tests/CapCurveTest.cpp)
    target_link_libraries(CapCurveTest PRIVATE StatCapsCore)
    statcaps_configure(CapCurveTest)
    add_test(NAME CapCurveTest COMMAND CapCurveTest)

    add_executable(LevelUpCaptureTest tests/LevelUpCaptureTest.cpp)
    target_link_libraries(LevelUpCaptureTest PRIVATE StatCapsCore)
    statcaps_configure(LevelUpCaptureTest)
    add_test(NAME LevelUpCaptureTest COMMAND LevelUpCaptureTest)

    add_executable(PaneRecorderTest tests/PaneRecorderTest.cpp)
    target_link_libraries(PaneRecorderTest PRIVATE StatCapsOverlay)
    statcaps_configure(PaneRecorderTest)
    add_test(NAME PaneRecorderTest COMMAND PaneRecorderTest)

    add_executable(NativeTest tests/NativeTest.cpp)
    target_link_libraries(NativeTest PRIVATE StatCapsNative)
    statcaps_configure(NativeTest)
    add_dependencies(NativeTest Nioh1StatCapsDiagnostic Nioh1StatCaps)
    add_test(NAME NativeTest COMMAND NativeTest
        $<TARGET_FILE:Nioh1StatCapsDiagnostic> $<TARGET_FILE:Nioh1StatCaps>)
endif()
