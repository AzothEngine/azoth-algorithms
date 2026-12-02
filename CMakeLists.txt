# Copyright (c) 2026 Ian Pike.
# SPDX-License-Identifier: LicenseRef-Azoth-Public-1.0 OR LicenseRef-Azoth-Commercial
#
# Licensed under the Azoth Public License, Version 1.0 (the "License"). You may
# not use this file except in compliance with the License. You may obtain a copy
# of the License in LICENSES/LicenseRef-Azoth-Public-1.0.txt or in a LICENSE
# file at the root of the repository or package that contains this file.
#
# Unless a Commercial License covers it, copying, modifying, distributing,
# deploying, installing, or running this file, or Training an AI System on it,
# with notice of the License accepts the License as its Section 8 provides. The
# License allows noncommercial use only, requires everything built from this
# file, including trained models and their weights, to be shared under the
# License with its source, and forbids Military Use and License Washing. Text
# and data mining of this file is reserved under Section 11.5 of the License.
#
# This file is provided "AS IS", WITHOUT WARRANTY OF ANY KIND. See the License
# for the terms governing it.
#
# Commercial licensing: ianpike98cs@gmail.com.

cmake_minimum_required(VERSION 4.3)
project(AzothAlgorithms VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(AZOTH_ALGORITHMS_BUILD_TESTS "Build algorithms tests" ${PROJECT_IS_TOP_LEVEL})

include(cmake/Sources.cmake)

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/__harness/InTree.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/__harness/InTree.cmake")
    azoth_package_sources(algorithms)
else()
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/AzothPublicSources.cmake")
    azoth_public_sources(algorithms)
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(AzothLibrary)

azoth_library_layout("${CMAKE_CURRENT_SOURCE_DIR}")

azoth_library_dependency(base AzothBase azoth::base)
azoth_library_dependency(core AzothCore azoth::core)

add_library(azoth_algorithms INTERFACE)
add_library(azoth::algorithms ALIAS azoth_algorithms)
azoth_library_headers(azoth_algorithms "${AZOTH_LIBRARY_SOURCE_ROOT}" ${AZOTH_ALGORITHMS_HEADERS})
target_link_libraries(azoth_algorithms INTERFACE azoth::base azoth::core)

add_library(azoth_algorithms_headers INTERFACE)
target_link_libraries(azoth_algorithms_headers INTERFACE azoth::algorithms)
set(_include_root "${CMAKE_CURRENT_BINARY_DIR}/include/azoth_algorithms")
list(TRANSFORM AZOTH_ALGORITHMS_HEADERS PREPEND "${_include_root}/" OUTPUT_VARIABLE _headers)
target_sources(azoth_algorithms_headers INTERFACE FILE_SET HEADERS BASE_DIRS "${_include_root}" FILES ${_headers})
set_source_files_properties(${_headers} PROPERTIES LANGUAGE CXX HEADER_FILE_ONLY ON)
set_property(TARGET azoth_algorithms_headers PROPERTY VERIFY_INTERFACE_HEADER_SETS ON)

azoth_library_install(azoth_algorithms AzothAlgorithms algorithms AzothBase AzothCore)
azoth_library_notices(AzothAlgorithms "${AZOTH_LIBRARY_SOURCE_ROOT}" "${CMAKE_CURRENT_SOURCE_DIR}")

if(AZOTH_ALGORITHMS_BUILD_TESTS)
    enable_testing()
    azoth_library_test_dependency()
    include(GoogleTest)
    list(TRANSFORM AZOTH_ALGORITHMS_TESTS PREPEND "${AZOTH_LIBRARY_SOURCE_ROOT}/tests/")
    add_executable(azoth_algorithms_tests ${AZOTH_ALGORITHMS_TESTS})
    target_link_libraries(azoth_algorithms_tests PRIVATE GTest::gtest_main azoth::algorithms)
    gtest_discover_tests(azoth_algorithms_tests)
endif()
