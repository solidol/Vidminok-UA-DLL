cmake_minimum_required(VERSION 3.27)
project(GCase LANGUAGES CXX)

if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_VS_PLATFORM_NAME MATCHES "^(Win32|x64)$")
    message(FATAL_ERROR "Select an MSVC Visual Studio generator with -A Win32 or -A x64")
endif()

add_library(g_case_probe SHARED src/probe/probe.cpp)
if(CMAKE_VS_PLATFORM_NAME STREQUAL "Win32")
    target_sources(g_case_probe PRIVATE src/probe/exports_x86.def)
else()
    target_sources(g_case_probe PRIVATE src/probe/exports_x64.def)
endif()
target_include_directories(g_case_probe PRIVATE include)
target_compile_features(g_case_probe PRIVATE cxx_std_17)
target_compile_options(g_case_probe PRIVATE /W4 /utf-8)
target_compile_definitions(g_case_probe PRIVATE _WIN32_WINNT=0x0601)
target_link_libraries(g_case_probe PRIVATE oleaut32 uuid)

enable_language(RC)
set(G_CASE_BUILTIN_DICTIONARY "${CMAKE_CURRENT_SOURCE_DIR}/data/builtin_names.tsv")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${G_CASE_BUILTIN_DICTIONARY}")
file(SHA256 "${G_CASE_BUILTIN_DICTIONARY}" G_CASE_BUILTIN_DICTIONARY_HASH)
configure_file(src/dictionary/builtin.rc.in "${CMAKE_CURRENT_BINARY_DIR}/g_case_builtin.rc" @ONLY)

add_library(g_case SHARED src/api.cpp src/core/given_name.cpp
    src/core/full_name.cpp src/core/organization.cpp
    src/dictionary/dictionary.cpp "${CMAKE_CURRENT_BINARY_DIR}/g_case_builtin.rc")
if(CMAKE_VS_PLATFORM_NAME STREQUAL "Win32")
    target_sources(g_case PRIVATE src/exports_x86.def src/legacy/ansi.cpp)
else()
    target_sources(g_case PRIVATE src/exports_x64.def)
endif()
target_include_directories(g_case PRIVATE include)
target_compile_features(g_case PRIVATE cxx_std_17)
target_compile_options(g_case PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/W4;/utf-8;/EHsc>")
target_compile_definitions(g_case PRIVATE _WIN32_WINNT=0x0601)

add_executable(g_case_probe_client examples/abi-probe/probe_client.cpp)
target_include_directories(g_case_probe_client PRIVATE include)
target_compile_features(g_case_probe_client PRIVATE cxx_std_17)
target_compile_options(g_case_probe_client PRIVATE /W4 /utf-8)

# Use the static CRT for this probe. OS compatibility still requires runtime verification.
# Для прототипу використовується статична CRT. Сумісність з ОС слід перевірити запуском.
set_property(TARGET g_case g_case_probe g_case_probe_client PROPERTY
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
