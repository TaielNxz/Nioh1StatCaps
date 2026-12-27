cmake_minimum_required(VERSION 3.20)
project(Nioh1StatCaps LANGUAGES CXX)

include(CTest)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Nioh1StatCaps requires Windows x64.")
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
    src/diagnostic/LevelUpCapture.cpp)
target_include_directories(StatCapsCore PUBLIC src)
statcaps_configure(StatCapsCore)

# Windows access shared by the DLL and its tests.
add_library(StatCapsNative STATIC
    native/HostIdentity.cpp
    native/ProcessMemoryReader.cpp)
target_include_directories(StatCapsNative PUBLIC native)
target_link_libraries(StatCapsNative PUBLIC StatCapsCore bcrypt)
statcaps_configure(StatCapsNative)

# Read-only diagnostic. Not the final mod.
add_library(Nioh1StatCapsDiagnostic MODULE native/DiagnosticModule.cpp)
target_link_libraries(Nioh1StatCapsDiagnostic PRIVATE StatCapsNative)
statcaps_configure(Nioh1StatCapsDiagnostic)

if(BUILD_TESTING)
    # Local aids. They need a captured table, so they are not part of CTest.
    add_executable(CapReport tools/CapReport.cpp)
    target_link_libraries(CapReport PRIVATE StatCapsCore)
    statcaps_configure(CapReport)

    add_executable(CapCurveTest tests/CapCurveTest.cpp)
    target_link_libraries(CapCurveTest PRIVATE StatCapsCore)
    statcaps_configure(CapCurveTest)
    add_test(NAME CapCurveTest COMMAND CapCurveTest)

    add_executable(LevelUpCaptureTest tests/LevelUpCaptureTest.cpp)
    target_link_libraries(LevelUpCaptureTest PRIVATE StatCapsCore)
    statcaps_configure(LevelUpCaptureTest)
    add_test(NAME LevelUpCaptureTest COMMAND LevelUpCaptureTest)
endif()
