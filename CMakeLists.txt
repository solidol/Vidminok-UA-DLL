cmake_minimum_required(VERSION 3.27)
project(GCase VERSION 0.3.7.59 LANGUAGES C CXX)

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
configure_file(src/version.rc.in "${CMAKE_CURRENT_BINARY_DIR}/g_case_version.rc" @ONLY)
set(G_CASE_BUILTIN_DICTIONARY "${CMAKE_CURRENT_SOURCE_DIR}/data/builtin_names.tsv")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${G_CASE_BUILTIN_DICTIONARY}")
file(SHA256 "${G_CASE_BUILTIN_DICTIONARY}" G_CASE_BUILTIN_DICTIONARY_HASH)
configure_file(src/dictionary/builtin.rc.in "${CMAKE_CURRENT_BINARY_DIR}/g_case_builtin.rc" @ONLY)

add_library(g_case SHARED src/api.cpp src/core/given_name.cpp
    src/core/full_name.cpp src/core/organization.cpp
    src/dictionary/dictionary.cpp src/legacy/ansi.cpp "${CMAKE_CURRENT_BINARY_DIR}/g_case_builtin.rc"
    "${CMAKE_CURRENT_BINARY_DIR}/g_case_version.rc")
if(CMAKE_VS_PLATFORM_NAME STREQUAL "Win32")
    target_sources(g_case PRIVATE src/exports_x86.def)
else()
    target_sources(g_case PRIVATE src/exports_x64.def)
endif()
target_include_directories(g_case PRIVATE include)
target_compile_features(g_case PRIVATE cxx_std_17)
target_compile_options(g_case PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/W4;/utf-8;/EHsc>")
target_compile_definitions(g_case PRIVATE _WIN32_WINNT=0x0601)

# A forwarder-only DLL shares GCase's implementation and dictionary state.
# DLL з перенаправленням використовує спільні реалізацію та стан словника GCase.
add_library(padeg_ua SHARED src/legacy/forwarder_anchor.c
    "${CMAKE_CURRENT_BINARY_DIR}/g_case_version.rc")
set_target_properties(padeg_ua PROPERTIES LINKER_LANGUAGE C RUNTIME_OUTPUT_NAME padeg_ua)
target_link_options(padeg_ua PRIVATE /NOENTRY)
add_dependencies(padeg_ua g_case)

cmake_host_system_information(RESULT G_CASE_SDK_ROOT QUERY WINDOWS_REGISTRY
    "HKLM/SOFTWARE/Microsoft/Windows Kits/Installed Roots" VALUE KitsRoot10 VIEW 32)
set(G_CASE_SDK_VERSION "${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}")
set(G_CASE_SDK_INCLUDE "${G_CASE_SDK_ROOT}/Include/${G_CASE_SDK_VERSION}")
find_program(G_CASE_MIDL midl
    HINTS "${G_CASE_SDK_ROOT}/bin/${G_CASE_SDK_VERSION}/x64" REQUIRED)
set(G_CASE_OFFICE_TLB "${CMAKE_CURRENT_BINARY_DIR}/declension.tlb")
set(G_CASE_OFFICE_HEADER "${CMAKE_CURRENT_BINARY_DIR}/declension_h.h")
if(CMAKE_VS_PLATFORM_NAME STREQUAL "Win32")
    set(G_CASE_MIDL_ENV win32)
    set(G_CASE_OFFICE_EXPORTS adapters/office/exports_x86.def)
else()
    set(G_CASE_MIDL_ENV amd64)
    set(G_CASE_OFFICE_EXPORTS adapters/office/exports_x64.def)
endif()
get_filename_component(G_CASE_COMPILER_DIRECTORY "${CMAKE_CXX_COMPILER}" DIRECTORY)
add_custom_command(OUTPUT "${G_CASE_OFFICE_TLB}" "${G_CASE_OFFICE_HEADER}"
    COMMAND "${CMAKE_COMMAND}" "-DMIDL=${G_CASE_MIDL}" "-DARCH=${G_CASE_MIDL_ENV}"
        "-DCOMPILER_DIRECTORY=${G_CASE_COMPILER_DIRECTORY}" "-DSDK_INCLUDE=${G_CASE_SDK_INCLUDE}"
        "-DOUTPUT_DIRECTORY=${CMAKE_CURRENT_BINARY_DIR}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/adapters/office/run_midl.cmake"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/adapters/office"
    DEPENDS adapters/office/declension.idl adapters/office/run_midl.cmake
    VERBATIM)
configure_file(adapters/office/module.rc.in "${CMAKE_CURRENT_BINARY_DIR}/g_case_office.rc" @ONLY)
add_library(g_case_office SHARED adapters/office/adapter.cpp ${G_CASE_OFFICE_EXPORTS}
    "${G_CASE_OFFICE_TLB}" "${G_CASE_OFFICE_HEADER}" "${CMAKE_CURRENT_BINARY_DIR}/g_case_office.rc"
    "${CMAKE_CURRENT_BINARY_DIR}/g_case_version.rc")
add_dependencies(g_case_office g_case)
target_include_directories(g_case_office PRIVATE include "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_features(g_case_office PRIVATE cxx_std_17)
target_compile_options(g_case_office PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/W4;/utf-8;/EHsc>")
target_compile_definitions(g_case_office PRIVATE _WIN32_WINNT=0x0601 UNICODE _UNICODE)
target_link_libraries(g_case_office PRIVATE ole32 oleaut32 advapi32 uuid)

add_executable(g_case_probe_client examples/abi-probe/probe_client.cpp)
target_include_directories(g_case_probe_client PRIVATE include)
target_compile_features(g_case_probe_client PRIVATE cxx_std_17)
target_compile_options(g_case_probe_client PRIVATE /W4 /utf-8 /EHsc)

add_executable(g_case_decline examples/decline-name/decline.c)
target_compile_features(g_case_decline PRIVATE c_std_11)
target_compile_options(g_case_decline PRIVATE /W4 /utf-8)
target_include_directories(g_case_decline PRIVATE include)
add_dependencies(g_case_decline g_case)

# Keep the default dictionary alongside the DLL in local build configurations.
# Копіюємо типовий словник поруч із DLL у локальних конфігураціях збірки.
set(G_CASE_EXTERNAL_DICTIONARIES data/given_names.tsv data/surnames.tsv data/grammar_forms.tsv)
add_custom_target(g_case_runtime_dictionary ALL
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:g_case>/data"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        ${G_CASE_EXTERNAL_DICTIONARIES} "$<TARGET_FILE_DIR:g_case>/data"
    DEPENDS g_case
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    VERBATIM)

# Use the static CRT for this probe. OS compatibility still requires runtime verification.
# Для прототипу використовується статична CRT. Сумісність з ОС слід перевірити запуском.
set_property(TARGET g_case g_case_office g_case_probe g_case_probe_client g_case_decline PROPERTY
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

install(TARGETS g_case g_case_office g_case_decline padeg_ua RUNTIME DESTINATION bin)
install(FILES include/g_case/api.h include/g_case/api.hpp DESTINATION include/g_case)
install(DIRECTORY bindings/ DESTINATION bindings)
install(FILES README.md DESTINATION .)
install(FILES examples/office/GCaseExample.bas DESTINATION examples/office)
install(FILES examples/abi-probe/probe_client.cpp DESTINATION examples/abi-probe)
install(FILES examples/decline-name/decline.c DESTINATION examples/decline-name)
install(FILES examples/delphi-probe/GCaseDelphiProbe.dpr examples/delphi-probe/GCaseDelphiProbe.dproj
    DESTINATION examples/delphi-probe)
install(FILES docs/office.md docs/dictionary.md docs/organization-and-ansi.md docs/windows-probe.md
    docs/native-client.md
    docs/developer-api.md docs/legacy-baseline.md
    DESTINATION docs)
install(FILES data/builtin_names.tsv data/exceptions.example.tsv DESTINATION data)
install(FILES ${G_CASE_EXTERNAL_DICTIONARIES} DESTINATION bin/data)

if(CMAKE_VS_PLATFORM_NAME STREQUAL "Win32")
    set(G_CASE_REGISTRAR_FALLBACK "if exist \"%SystemRoot%\\SysWOW64\\regsvr32.exe\" set \"G_CASE_REGSVR=%SystemRoot%\\SysWOW64\\regsvr32.exe\"")
else()
    set(G_CASE_REGISTRAR_FALLBACK "if exist \"%SystemRoot%\\Sysnative\\regsvr32.exe\" set \"G_CASE_REGSVR=%SystemRoot%\\Sysnative\\regsvr32.exe\"")
endif()
set(G_CASE_REGISTRATION_MODE "")
configure_file(adapters/office/register.bat.in "${CMAKE_CURRENT_BINARY_DIR}/register_g_case.bat" @ONLY NEWLINE_STYLE CRLF)
set(G_CASE_REGISTRATION_MODE "/u ")
configure_file(adapters/office/register.bat.in "${CMAKE_CURRENT_BINARY_DIR}/unregister_g_case.bat" @ONLY NEWLINE_STYLE CRLF)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/register_g_case.bat"
    "${CMAKE_CURRENT_BINARY_DIR}/unregister_g_case.bat" DESTINATION bin)
