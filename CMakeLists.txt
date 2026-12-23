cmake_minimum_required(VERSION 3.16)

project(libAutoUpdater
    VERSION 0.1.5
    DESCRIPTION "C++17 cross-platform desktop online update library"
    LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

option(LIBAUTOUPDATER_BUILD_UPDATER "Build the external updater executable" ON)
option(LIBAUTOUPDATER_BUILD_EXAMPLES "Build examples" ON)
option(LIBAUTOUPDATER_BUILD_TESTS "Build tests" ON)
option(LIBAUTOUPDATER_WITH_CURL "Build libcurl network adapter when available" ON)
option(LIBAUTOUPDATER_REQUIRE_CURL "Fail configure if libcurl network adapter cannot be built" OFF)
option(LIBAUTOUPDATER_WITH_WINHTTP "Build native WinHTTP network adapter on Windows when libcurl is unavailable" ON)
option(LIBAUTOUPDATER_WITH_CFNETWORK "Build native CFNetwork adapter on Apple platforms when libcurl is unavailable" ON)
option(LIBAUTOUPDATER_WITH_OPENSSL "Build OpenSSL signature verifier when available" ON)
option(LIBAUTOUPDATER_REQUIRE_OPENSSL "Fail configure if OpenSSL signature verifier cannot be built" OFF)
option(LIBAUTOUPDATER_WITH_QT "Build optional Qt example when Qt6 is available" OFF)
option(LIBAUTOUPDATER_ENABLE_WARNINGS "Enable common compiler warnings for project targets" ON)
option(LIBAUTOUPDATER_WARNINGS_AS_ERRORS "Treat project compiler warnings as errors" OFF)
option(LIBAUTOUPDATER_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer on supported compilers" OFF)
option(LIBAUTOUPDATER_ENABLE_COVERAGE "Enable coverage instrumentation on GCC/Clang-style compilers" OFF)

if(LIBAUTOUPDATER_BUILD_TESTS)
    enable_testing()
endif()

set(LIBAUTOUPDATER_CONFIG_REQUIRES_CURL FALSE)
set(LIBAUTOUPDATER_CONFIG_REQUIRES_OPENSSL FALSE)
set(LIBAUTOUPDATER_HAS_HTTP_BACKEND FALSE)
set(LIBAUTOUPDATER_SBOM_DEPENDENCIES "")

function(libautoupdater_json_escape output value)
    string(REPLACE "\\" "\\\\" escaped "${value}")
    string(REPLACE "\"" "\\\"" escaped "${escaped}")
    string(REPLACE "\r" "\\r" escaped "${escaped}")
    string(REPLACE "\n" "\\n" escaped "${escaped}")
    string(REPLACE "\t" "\\t" escaped "${escaped}")
    set(${output} "${escaped}" PARENT_SCOPE)
endfunction()

function(libautoupdater_append_sbom_dependency name spdx_id version download_location license supplier)
    libautoupdater_json_escape(escaped_name "${name}")
    libautoupdater_json_escape(escaped_spdx_id "${spdx_id}")
    libautoupdater_json_escape(escaped_version "${version}")
    libautoupdater_json_escape(escaped_download_location "${download_location}")
    libautoupdater_json_escape(escaped_license "${license}")
    libautoupdater_json_escape(escaped_supplier "${supplier}")
    string(CONCAT entry
        "    {\n"
        "      \"name\": \"${escaped_name}\",\n"
        "      \"SPDXID\": \"${escaped_spdx_id}\",\n"
        "      \"versionInfo\": \"${escaped_version}\",\n"
        "      \"downloadLocation\": \"${escaped_download_location}\",\n"
        "      \"licenseDeclared\": \"${escaped_license}\",\n"
        "      \"supplier\": \"${escaped_supplier}\"\n"
        "    }")
    if(LIBAUTOUPDATER_SBOM_DEPENDENCIES)
        set(dependencies "${LIBAUTOUPDATER_SBOM_DEPENDENCIES},\n${entry}")
    else()
        set(dependencies "${entry}")
    endif()
    set(LIBAUTOUPDATER_SBOM_DEPENDENCIES "${dependencies}" PARENT_SCOPE)
endfunction()

if(LIBAUTOUPDATER_REQUIRE_CURL AND NOT LIBAUTOUPDATER_WITH_CURL)
    message(FATAL_ERROR "LIBAUTOUPDATER_REQUIRE_CURL=ON requires LIBAUTOUPDATER_WITH_CURL=ON")
endif()

if(LIBAUTOUPDATER_REQUIRE_OPENSSL AND NOT LIBAUTOUPDATER_WITH_OPENSSL)
    message(FATAL_ERROR "LIBAUTOUPDATER_REQUIRE_OPENSSL=ON requires LIBAUTOUPDATER_WITH_OPENSSL=ON")
endif()

if(LIBAUTOUPDATER_ENABLE_SANITIZERS)
    if(MSVC)
        message(FATAL_ERROR "LIBAUTOUPDATER_ENABLE_SANITIZERS is supported only on GCC/Clang-style compilers")
    else()
        add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address,undefined)
        # A statically linked sanitizer-instrumented library cannot be linked
        # into a consumer executable that does not also link the sanitizer
        # runtime. Record the flags so the installed-package consumer probe can
        # reproduce the same instrumentation.
        set(LIBAUTOUPDATER_PACKAGE_CONSUMER_CXX_FLAGS
            "-fsanitize=address,undefined -fno-omit-frame-pointer" CACHE INTERNAL "")
        set(LIBAUTOUPDATER_PACKAGE_CONSUMER_LINK_FLAGS
            "-fsanitize=address,undefined" CACHE INTERNAL "")
    endif()
endif()

if(LIBAUTOUPDATER_ENABLE_COVERAGE)
    if(MSVC)
        message(FATAL_ERROR "LIBAUTOUPDATER_ENABLE_COVERAGE is supported only on GCC/Clang-style compilers")
    else()
        add_compile_options(--coverage -O0 -g)
        add_link_options(--coverage)
        set(LIBAUTOUPDATER_PACKAGE_CONSUMER_CXX_FLAGS
            "--coverage -O0 -g" CACHE INTERNAL "")
        set(LIBAUTOUPDATER_PACKAGE_CONSUMER_LINK_FLAGS
            "--coverage" CACHE INTERNAL "")
    endif()
endif()

if(MSVC)
    add_compile_options(/utf-8)
endif()

function(libautoupdater_apply_project_warnings target)
    if(NOT LIBAUTOUPDATER_ENABLE_WARNINGS)
        return()
    endif()

    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
        if(LIBAUTOUPDATER_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
        if(LIBAUTOUPDATER_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()

set(LIBAUTOUPDATER_PUBLIC_HEADERS
    include/libAutoUpdater/ApplyPlan.h
    include/libAutoUpdater/Config.h
    include/libAutoUpdater/Error.h
    include/libAutoUpdater/Manifest.h
    include/libAutoUpdater/ResourceLimits.h
    include/libAutoUpdater/Result.h
    include/libAutoUpdater/Types.h
    include/libAutoUpdater/Updater.h
    include/libAutoUpdater/Version.h
    include/libAutoUpdater/interfaces/IEventDispatcher.h
    include/libAutoUpdater/interfaces/IFileSystem.h
    include/libAutoUpdater/interfaces/IRootedFileSystem.h
    include/libAutoUpdater/interfaces/IHashProvider.h
    include/libAutoUpdater/interfaces/INetworkClient.h
    include/libAutoUpdater/interfaces/IProcessLauncher.h
    include/libAutoUpdater/interfaces/ISignatureVerifier.h
    include/libAutoUpdater/interfaces/IStateStore.h)

set(LIBAUTOUPDATER_SOURCES
    src/ApplyLauncher.cpp
    src/ApplyPlan.cpp
    src/ApplyPlanWriter.cpp
    src/ApplyTransactionReceipt.cpp
    src/DownloadExecutor.cpp
    src/Error.cpp
    src/LocalSnapshotBuilder.cpp
    src/Manifest.cpp
    src/ManifestFetcher.cpp
    src/ManifestVerifier.cpp
    src/NetworkLimits.cpp
    src/NetworkRequest.cpp
    src/UpdatePlanner.cpp
    src/Updater.cpp
    src/UrlPolicy.cpp
    src/Version.cpp
    src/default/BasicNetworkClient.cpp
    src/default/DirectDispatcher.cpp
    src/default/JsonStateStore.cpp
    src/default/LocalNetworkFile.cpp
    src/default/NullSignatureVerifier.cpp
    src/default/ProcessLauncher.cpp
    src/default/Sha256HashProvider.cpp
    src/default/StdFileSystem.cpp
    src/util/Json.cpp
    src/util/BoundedFile.cpp
    src/util/PathUtil.cpp
    src/util/Rfc3339.cpp
    src/util/Sha256.cpp
    src/util/UrlUtil.cpp)

if(WIN32)
    list(APPEND LIBAUTOUPDATER_SOURCES src/default/RootedFileSystemWindows.cpp)
else()
    list(APPEND LIBAUTOUPDATER_SOURCES src/default/RootedFileSystemPosix.cpp)
endif()

add_library(libAutoUpdater ${LIBAUTOUPDATER_PUBLIC_HEADERS} ${LIBAUTOUPDATER_SOURCES})
add_library(libAutoUpdater::libAutoUpdater ALIAS libAutoUpdater)

if(WIN32 AND BUILD_SHARED_LIBS)
    # Keep the public headers free of platform-specific import/export annotations
    # while still producing an import library for supported Windows toolchains.
    set_target_properties(libAutoUpdater PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
endif()

libautoupdater_apply_project_warnings(libAutoUpdater)

target_compile_features(libAutoUpdater PUBLIC cxx_std_17)
target_include_directories(libAutoUpdater
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_compile_definitions(libAutoUpdater
    PRIVATE
        LIBAUTOUPDATER_VERSION="${PROJECT_VERSION}")

if(WIN32)
    target_compile_definitions(libAutoUpdater PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(libAutoUpdater PRIVATE advapi32)
endif()

if(LIBAUTOUPDATER_WITH_CURL)
    find_package(CURL 7.19.4 QUIET)
    if(CURL_FOUND)
        target_sources(libAutoUpdater PRIVATE src/default/CurlNetworkClient.cpp)
        target_link_libraries(libAutoUpdater PRIVATE CURL::libcurl)
        target_compile_definitions(libAutoUpdater PRIVATE LIBAUTOUPDATER_HAS_CURL=1)
        set(LIBAUTOUPDATER_CONFIG_REQUIRES_CURL TRUE)
        set(LIBAUTOUPDATER_HAS_HTTP_BACKEND TRUE)
        set(libautoupdater_curl_version "${CURL_VERSION}")
        if(NOT libautoupdater_curl_version)
            set(libautoupdater_curl_version "${CURL_VERSION_STRING}")
        endif()
        if(NOT libautoupdater_curl_version)
            set(libautoupdater_curl_version "NOASSERTION")
        endif()
        libautoupdater_append_sbom_dependency(
            "CURL"
            "SPDXRef-Package-CURL"
            "${libautoupdater_curl_version}"
            "https://curl.se/"
            "curl"
            "Organization: curl")
    elseif(LIBAUTOUPDATER_REQUIRE_CURL)
        message(FATAL_ERROR "LIBAUTOUPDATER_REQUIRE_CURL=ON but CMake could not find CURL 7.19.4 or newer")
    endif()
endif()

if(WIN32 AND LIBAUTOUPDATER_WITH_WINHTTP AND NOT LIBAUTOUPDATER_HAS_HTTP_BACKEND)
    target_sources(libAutoUpdater PRIVATE src/default/WinHttpNetworkClient.cpp)
    target_link_libraries(libAutoUpdater PRIVATE winhttp)
    target_compile_definitions(libAutoUpdater PRIVATE LIBAUTOUPDATER_HAS_WINHTTP=1)
    set(LIBAUTOUPDATER_HAS_HTTP_BACKEND TRUE)
    libautoupdater_append_sbom_dependency(
        "WinHTTP"
        "SPDXRef-Package-WinHTTP"
        "NOASSERTION"
        "https://learn.microsoft.com/windows/win32/winhttp/about-winhttp"
        "NOASSERTION"
        "Organization: Microsoft Corporation")
endif()

if(APPLE AND LIBAUTOUPDATER_WITH_CFNETWORK AND NOT LIBAUTOUPDATER_HAS_HTTP_BACKEND)
    target_sources(libAutoUpdater PRIVATE src/default/CfNetworkClient.cpp)
    set_source_files_properties(src/default/CfNetworkClient.cpp PROPERTIES COMPILE_OPTIONS "-Wno-deprecated-declarations")
    target_link_libraries(libAutoUpdater PRIVATE "-framework CFNetwork" "-framework CoreFoundation")
    target_compile_definitions(libAutoUpdater PRIVATE LIBAUTOUPDATER_HAS_CFNETWORK=1)
    set(LIBAUTOUPDATER_HAS_HTTP_BACKEND TRUE)
    libautoupdater_append_sbom_dependency(
        "CFNetwork"
        "SPDXRef-Package-CFNetwork"
        "NOASSERTION"
        "https://developer.apple.com/documentation/cfnetwork"
        "NOASSERTION"
        "Organization: Apple Inc.")
endif()

if(LIBAUTOUPDATER_WITH_OPENSSL)
    find_package(OpenSSL 1.1.1 COMPONENTS Crypto QUIET)
    if(OpenSSL_FOUND)
        target_sources(libAutoUpdater PRIVATE src/default/OpenSslSignatureVerifier.cpp)
        target_link_libraries(libAutoUpdater PRIVATE OpenSSL::Crypto)
        target_compile_definitions(libAutoUpdater PRIVATE LIBAUTOUPDATER_HAS_OPENSSL=1)
        set(LIBAUTOUPDATER_CONFIG_REQUIRES_OPENSSL TRUE)
        set(libautoupdater_openssl_version "${OPENSSL_VERSION}")
        if(NOT libautoupdater_openssl_version)
            set(libautoupdater_openssl_version "${OpenSSL_VERSION}")
        endif()
        if(NOT libautoupdater_openssl_version)
            set(libautoupdater_openssl_version "NOASSERTION")
        endif()
        libautoupdater_append_sbom_dependency(
            "OpenSSL"
            "SPDXRef-Package-OpenSSL"
            "${libautoupdater_openssl_version}"
            "https://www.openssl.org/"
            "NOASSERTION"
            "Organization: OpenSSL Software Foundation")
    elseif(LIBAUTOUPDATER_REQUIRE_OPENSSL)
        message(FATAL_ERROR
            "LIBAUTOUPDATER_REQUIRE_OPENSSL=ON but CMake could not find the OpenSSL Crypto component at version 1.1.1 or newer")
    endif()
endif()

configure_file(
    cmake/sbom-dependencies.json.in
    ${CMAKE_CURRENT_BINARY_DIR}/libAutoUpdater-sbom-dependencies.json
    @ONLY)

if(LIBAUTOUPDATER_BUILD_UPDATER)
    add_subdirectory(updater)
endif()

if(LIBAUTOUPDATER_BUILD_EXAMPLES)
    add_subdirectory(examples/cli)
    if(LIBAUTOUPDATER_WITH_QT)
        add_subdirectory(examples/qt)
    endif()
endif()

if(LIBAUTOUPDATER_BUILD_TESTS)
    add_subdirectory(tests)
endif()

install(TARGETS libAutoUpdater
    EXPORT libAutoUpdaterTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

install(DIRECTORY include/libAutoUpdater
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

install(EXPORT libAutoUpdaterTargets
    FILE libAutoUpdaterTargets.cmake
    NAMESPACE libAutoUpdater::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/libAutoUpdater)

configure_package_config_file(
    cmake/libAutoUpdaterConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/libAutoUpdaterConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/libAutoUpdater)

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/libAutoUpdaterConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    # 0.x releases may break the API between minor versions.
    COMPATIBILITY SameMinorVersion)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/libAutoUpdaterConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/libAutoUpdaterConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/libAutoUpdater)
