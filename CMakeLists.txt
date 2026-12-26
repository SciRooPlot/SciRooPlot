cmake_minimum_required(VERSION 3.27)

project(
  SciRooPlot
  VERSION 4.2.0
  LANGUAGES CXX
)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
  message(FATAL_ERROR "In-source builds are not allowed. Please run cmake in a separate build directory.")
endif()

# -----------------------
# Global project settings
# -----------------------
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_INSTALL_RPATH_USE_LINK_PATH TRUE)

# get compile_commands.json for clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# needed for when fetching and building fmt on the fly
set(CMAKE_POSITION_INDEPENDENT_CODE ON)


if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type (Debug, Release, RelWithDebInfo, MinSizeRel)" FORCE)
endif()

if(APPLE)
  set(CMAKE_MACOSX_RPATH ON)
endif()

# avoid accidental installs to system's default install directory
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
  set(CMAKE_INSTALL_PREFIX "${CMAKE_SOURCE_DIR}/install" CACHE PATH "Install prefix" FORCE)
  message(STATUS "No install prefix given, defaulting to ${CMAKE_INSTALL_PREFIX}")
endif()

include(GNUInstallDirs)
# match build tree structure to install tree
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/${CMAKE_INSTALL_BINDIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR})

# -----------------------
# Policies
# -----------------------
if(POLICY CMP0167)
    cmake_policy(SET CMP0167 NEW)   # modern Boost usage
endif()
if(POLICY CMP0219)
    cmake_policy(SET CMP0219 NEW)
endif()
set(CMAKE_POLICY_DEFAULT_CMP0219 NEW CACHE STRING "" FORCE)
# -----------------------
# Dependencies
# -----------------------
set(REQUIRED_ROOT_VERSION 6.36.04)
set(REQUIRED_BOOST_VERSION 1.74)
set(REQUIRED_FMT_VERSION 8.0.0)
set(REQUIRED_PYBIND11_VERSION 2.9)

find_package(ROOT ${REQUIRED_ROOT_VERSION} CONFIG REQUIRED)
find_package(Boost ${REQUIRED_BOOST_VERSION} REQUIRED)
set(FETCHED_FMT_VERSION 11.2.0)
set(FETCHED_PYBIND11_VERSION 3.0.1)
set(FETCHED_PYBIND11_COMMIT f5fbe867d2d26e4a0a9177a51f6e568868ad3dc8)  # the commit of tag v3.0.1: a moved tag is not followed
# a dependency fetched by an earlier configure is not downloaded again
function(fetch_message name version)
  if(EXISTS "${FETCHCONTENT_BASE_DIR}/${name}-src/CMakeLists.txt")
    message(STATUS "${name} not found or too old -- using ${name} ${version}, fetched before")
  else()
    message(STATUS "${name} not found or too old -- fetching ${name} ${version}")
  endif()
endfunction()

# with the version: an older fmt found without it would define fmt::fmt, and the fetched one could not
find_package(fmt ${REQUIRED_FMT_VERSION} CONFIG QUIET)
set(SCIROOPLOT_FMT_FETCHED OFF)
if(NOT fmt_FOUND)
  include(FetchContent)
  fetch_message(fmt ${FETCHED_FMT_VERSION})
  FetchContent_Declare(
    fmt
    URL https://github.com/fmtlib/fmt/releases/download/${FETCHED_FMT_VERSION}/fmt-${FETCHED_FMT_VERSION}.zip
    URL_HASH SHA256=203eb4e8aa0d746c62d8f903df58e0419e3751591bb53ff971096eaa0ebd4ec3
    DOWNLOAD_EXTRACT_TIMESTAMP OFF
  )
  FetchContent_MakeAvailable(fmt)
  set(fmt_VERSION ${FETCHED_FMT_VERSION})
  set(SCIROOPLOT_FMT_FETCHED ON)
endif()
# for srp info
if(SCIROOPLOT_FMT_FETCHED)
  set(SCIROOPLOT_FMT_INFO "(fetched by CMake)")
else()
  set(SCIROOPLOT_FMT_INFO "${fmt_DIR}")
endif()

message(STATUS "ROOT  version: ${ROOT_VERSION}")
message(STATUS "Boost version: ${Boost_VERSION}")
message(STATUS "fmt   version: ${fmt_VERSION}")

# -----------------------
# Python bindings
# -----------------------
option(BUILD_PYTHON_BINDINGS "build Python bindings" ON)
if(BUILD_PYTHON_BINDINGS)
  # the bindings run next to PyROOT, so they need the Python version ROOT was built for
  if(ROOT_pyroot_FOUND AND ROOT_PYTHON_VERSION)
    string(REGEX MATCH "^[0-9]+\\.[0-9]+" ROOT_PYTHON_MAJOR_MINOR "${ROOT_PYTHON_VERSION}")
    find_package(Python3 ${ROOT_PYTHON_MAJOR_MINOR} EXACT COMPONENTS Interpreter Development)
    set(PYTHON_NOT_FOUND_MESSAGE "Python ${ROOT_PYTHON_MAJOR_MINOR} (used by ROOT) not found -- disabling bindings")
  else()
    find_package(Python3 COMPONENTS Interpreter Development)
    set(PYTHON_NOT_FOUND_MESSAGE "Python not found -- disabling bindings")
  endif()
  if(NOT Python3_FOUND)
    message(WARNING "${PYTHON_NOT_FOUND_MESSAGE}")
    set(BUILD_PYTHON_BINDINGS OFF CACHE BOOL "" FORCE)
  else()
    message(STATUS "Python version: ${Python3_VERSION}")
    message(STATUS "${Python3_EXECUTABLE}")
    set(SCIROOPLOT_PYTHON_DIR "${CMAKE_INSTALL_LIBDIR}/python${Python3_VERSION_MAJOR}.${Python3_VERSION_MINOR}/site-packages")
    set(PYBIND11_FINDPYTHON NEW)
    find_package(pybind11 ${REQUIRED_PYBIND11_VERSION} CONFIG QUIET)
    # a fetched pybind11 caches pybind11_FOUND: the target tells whether it is there in this configure
    if(pybind11_FOUND AND TARGET pybind11::module)
      set(SCIROOPLOT_PYBIND11_INFO "${pybind11_VERSION}  ${pybind11_DIR}")
    else()
      include(FetchContent)
      fetch_message(pybind11 ${FETCHED_PYBIND11_VERSION})
      FetchContent_Declare(
        pybind11
        GIT_REPOSITORY https://github.com/pybind/pybind11.git
        GIT_TAG ${FETCHED_PYBIND11_COMMIT}
      )
      FetchContent_MakeAvailable(pybind11)
      set(SCIROOPLOT_PYBIND11_INFO "${FETCHED_PYBIND11_VERSION}  (fetched by CMake)")
      if(NOT TARGET pybind11::module)
        message(WARNING "pybind11 not fetched -- disabling bindings")
        set(BUILD_PYTHON_BINDINGS OFF CACHE BOOL "" FORCE)
      endif()
    endif()
    message(STATUS "pybind11 version: ${SCIROOPLOT_PYBIND11_INFO}")
  endif()
endif()
if(NOT BUILD_PYTHON_BINDINGS)
  set(SCIROOPLOT_PYBIND11_INFO "none (no Python bindings)")
endif()

# -----------------------
# Common install RPATH
# -----------------------
get_target_property(_root_core_location ROOT::Core LOCATION)
get_filename_component(ROOT_LIBDIR "${_root_core_location}" DIRECTORY)
# from the programs to the library, by its folder: lib64 on Fedora, AlmaLinux and openSUSE
file(RELATIVE_PATH SCIROOPLOT_BIN_TO_LIB "${CMAKE_INSTALL_FULL_BINDIR}" "${CMAKE_INSTALL_FULL_LIBDIR}")
if(APPLE)
  set(SCIROOPLOT_RPATH
    "@loader_path/${SCIROOPLOT_BIN_TO_LIB}"
    "${ROOT_LIBDIR}"
  )
  set(SCIROOPLOT_PYTHON_RPATH
    "@loader_path/../.."
    "${ROOT_LIBDIR}"
  )
else()
  set(SCIROOPLOT_RPATH
    "$ORIGIN/${SCIROOPLOT_BIN_TO_LIB}"
    "${ROOT_LIBDIR}"
  )
  set(SCIROOPLOT_PYTHON_RPATH
    "$ORIGIN/../.."
    "${ROOT_LIBDIR}"
  )
endif()

# -----------------------
# GCC < 9 filesystem workaround
# -----------------------
if(CMAKE_COMPILER_IS_GNUCXX AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9.0)
  set(FILESYSTEM_LIB stdc++fs)
endif()

# -----------------------
# Compiler warnings
# -----------------------
option(SCIROOPLOT_WARNINGS_AS_ERRORS "Treat compiler warnings as errors (used in CI)" OFF)
add_compile_options(-Wall -Wextra -Wextra-semi -Wno-missing-field-initializers)
if(SCIROOPLOT_WARNINGS_AS_ERRORS)
  add_compile_options(-Werror)
endif()

# -----------------------
# Library
# -----------------------
add_library(SciRooPlot SHARED
  src/Plot.cpp
  src/PlotManager.cpp
  src/DataReader.cpp
  src/WindowBrowser.cpp
  src/OutputWriter.cpp
  src/PanelLayout.cpp
  src/PlotPainter.cpp
  src/DataSum.cpp
  src/DataTransforms.cpp
  src/BoxPlacer.cpp
  src/PlotHints.cpp
  src/Placeholders.cpp
  src/Config.cpp
  src/util/Strings.cpp
  src/util/Paths.cpp
  src/util/Grid.cpp
  src/util/HepData.cpp
  src/util/Tables.cpp
  src/util/PaintCommand.cpp
  src/util/CanvasWindow.cpp
  include/SciRooPlot/Plot.h
  include/SciRooPlot/PlotManager.h
  include/SciRooPlot/PanelLayout.h
  include/SciRooPlot/Logger.h
  src/Config.h
  src/PlotManagerImpl.h
  src/DataReader.h
  src/WindowBrowser.h
  src/OutputWriter.h
  src/PlotPainter.h
  src/DataSum.h
  src/DataTransforms.h
  src/BoxPlacer.h
  src/PlotHints.h
  src/HintIds.h
  src/Placeholders.h
  src/DataFrameRequest.h
  src/Validation.h
  src/util/Strings.h
  src/util/Paths.h
  src/util/PropertyTree.h
  src/util/PaintCommand.h
  src/util/CanvasWindow.h
  src/util/Regex.h
  src/util/RootContainers.h
  src/util/ScopeGuard.h
  src/util/TypeTraits.h
  src/util/Optional.h
  src/util/Binning.h
  src/util/Grid.h
  src/util/HepData.h
  src/util/Tables.h
)
add_library(SciRooPlot::SciRooPlot ALIAS SciRooPlot)

# the endings of table files: read by the library (util::kTableFileEndings) and offered by the tab completion of env.sh
set(SCIROOPLOT_TABLE_ENDINGS csv dat txt tsv tab)
list(JOIN SCIROOPLOT_TABLE_ENDINGS " " SCIROOPLOT_TABLE_ENDINGS_TEXT)
target_compile_definitions(SciRooPlot PRIVATE SCIROOPLOT_TABLE_ENDINGS="${SCIROOPLOT_TABLE_ENDINGS_TEXT}")

# this check of the sanitizer needs the types of ROOT's windows, whose library is not linked (loaded with the first window)
set_source_files_properties(src/util/CanvasWindow.cpp PROPERTIES COMPILE_OPTIONS "-fno-sanitize=vptr")

target_include_directories(SciRooPlot
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(SciRooPlot
  PUBLIC
    ROOT::Hist
    ROOT::Gpad
    ROOT::Net
    ROOT::ROOTDataFrame
    ROOT::Postscript
    Boost::headers
    fmt::fmt
    ${FILESYSTEM_LIB}
)

set_target_properties(SciRooPlot PROPERTIES
  INSTALL_RPATH "${SCIROOPLOT_RPATH}"
  BUILD_RPATH "${SCIROOPLOT_RPATH}"
)
set(ALL_TARGETS SciRooPlot)

if(BUILD_PYTHON_BINDINGS)
  # the comments of the headers as the descriptions of the methods in Python
  set(METHOD_DESCRIPTIONS ${CMAKE_CURRENT_BINARY_DIR}/python/MethodDescriptions.h)
  file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/python)
  add_custom_command(
    OUTPUT ${METHOD_DESCRIPTIONS}
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/scripts/generate-api-reference.py --descriptions ${METHOD_DESCRIPTIONS}
    DEPENDS
      scripts/generate-api-reference.py
      include/SciRooPlot/Plot.h
      include/SciRooPlot/PlotManager.h
      include/SciRooPlot/PanelLayout.h
    VERBATIM
  )
  pybind11_add_module(SciRooPlotPython
    python/PythonBindings.cpp
    ${METHOD_DESCRIPTIONS}
  )
  target_link_libraries(SciRooPlotPython PRIVATE SciRooPlot)
  target_include_directories(SciRooPlotPython PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_BINARY_DIR}/python)
  target_compile_definitions(SciRooPlotPython PRIVATE
    SCIROOPLOT_ROOT_PYTHON_DIR="${ROOT_LIBRARY_DIR}"
  )
  set_target_properties(SciRooPlotPython PROPERTIES
    BUILD_RPATH "${SCIROOPLOT_RPATH}"
    INSTALL_RPATH "${SCIROOPLOT_PYTHON_RPATH}"
    OUTPUT_NAME "SciRooPlot"
  )
  # says which Python to use when another one imports the module
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/python/SciRooPlot.py.in ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/SciRooPlot.py @ONLY)
  # type stubs for IDEs and type checkers, next to the module (generated with scripts/generate-python-stubs.py)
  add_custom_target(SciRooPlotPythonStubs ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
      ${CMAKE_CURRENT_SOURCE_DIR}/python/SciRooPlot-stubs ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/SciRooPlot-stubs
  )
endif()

# -----------------------
# Executables
# -----------------------
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/SciRooPlotHelpers.cmake)

add_plotting_executable(srp
  SOURCES apps/SciRooPlotApp.cpp
  INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/src
)
add_plotting_executable(plot
  SOURCES apps/PlotApp.cpp
  INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/src
)
set_target_properties(srp plot PROPERTIES
  INSTALL_RPATH "${SCIROOPLOT_RPATH}"
  BUILD_RPATH "${SCIROOPLOT_RPATH}"
)
list(APPEND ALL_TARGETS srp plot)

# the version srp reports, from git describe at every build: a build after new commits names them without configuring again
set(SCIROOPLOT_VERSION_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/SciRooPlotVersion.h")
add_custom_target(scirooplot_version ALL
  COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${PROJECT_SOURCE_DIR} -DVERSION=${PROJECT_VERSION} -DOUTPUT=${SCIROOPLOT_VERSION_HEADER}
          -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/GitVersion.cmake
  BYPRODUCTS ${SCIROOPLOT_VERSION_HEADER}
  COMMENT "Checking the version of the source tree"
)
add_dependencies(srp scirooplot_version)
target_include_directories(srp PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_compile_definitions(srp PRIVATE
    SCIROOPLOT_ROOT_EXECUTABLE="${ROOT_EXECUTABLE}"
    SCIROOPLOT_ROOT_VERSION="${ROOT_VERSION}"
    SCIROOPLOT_BUILD_TYPE="${CMAKE_BUILD_TYPE}"
    SCIROOPLOT_CXX_COMPILER="${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}"
    SCIROOPLOT_FMT_INFO="${SCIROOPLOT_FMT_INFO}"
    SCIROOPLOT_PYBIND11_INFO="${SCIROOPLOT_PYBIND11_INFO}"
)

# -----------------------
# Install
# -----------------------
include(CMakePackageConfigHelpers)

write_basic_package_version_file(
  "${CMAKE_CURRENT_BINARY_DIR}/SciRooPlotConfigVersion.cmake"
  VERSION ${PROJECT_VERSION}
  COMPATIBILITY AnyNewerVersion
)

# --- Build-tree config ---
configure_package_config_file(
  cmake/SciRooPlotConfig.cmake
  "${CMAKE_CURRENT_BINARY_DIR}/SciRooPlotConfig.cmake"
  INSTALL_DESTINATION "unused"
)
file(
  COPY "cmake/SciRooPlotHelpers.cmake"
  DESTINATION ${CMAKE_CURRENT_BINARY_DIR}
)
export(
  TARGETS SciRooPlot
  NAMESPACE SciRooPlot::
  FILE "${CMAKE_CURRENT_BINARY_DIR}/SciRooPlotTargets.cmake"
)
set(SCIROOPLOT_BUILD_DATA_DIR ${CMAKE_CURRENT_BINARY_DIR}/share/scirooplot)
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/templates
            DESTINATION ${SCIROOPLOT_BUILD_DATA_DIR}
            PATTERN ".*" EXCLUDE
	    PATTERN "__pycache__" EXCLUDE)

add_custom_command(
  OUTPUT ${SCIROOPLOT_BUILD_DATA_DIR}/ExampleData/.generated
  COMMAND ${CMAKE_COMMAND} -E make_directory ${SCIROOPLOT_BUILD_DATA_DIR}
  COMMAND ${ROOT_EXECUTABLE} -l -q -b
          ${CMAKE_CURRENT_SOURCE_DIR}/scripts/generateExampleData.C
  COMMAND ${CMAKE_COMMAND} -E touch
          ${SCIROOPLOT_BUILD_DATA_DIR}/ExampleData/.generated
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/scripts/generateExampleData.C
  WORKING_DIRECTORY ${SCIROOPLOT_BUILD_DATA_DIR}
  COMMENT "Generating example data"
)
add_custom_target(generate_example_data ALL
  DEPENDS ${SCIROOPLOT_BUILD_DATA_DIR}/ExampleData/.generated
)
add_dependencies(srp generate_example_data)

set(SCIROOPLOT_PYTHONPATH_DIR "${CMAKE_INSTALL_LIBDIR}")
# env.sh knows the interpreter only if the bindings are built (a Python found while they got disabled sets no PYTHONPATH)
if(BUILD_PYTHON_BINDINGS)
  set(SCIROOPLOT_BINDINGS_PYTHON "${Python3_EXECUTABLE}")
else()
  set(SCIROOPLOT_BINDINGS_PYTHON "")
endif()
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/packaging/env.sh.in
  ${SCIROOPLOT_BUILD_DATA_DIR}/env.sh
  @ONLY
)

# --- Install config ---
set(INSTALL_STAGE ${CMAKE_CURRENT_BINARY_DIR}/install_stage)
configure_package_config_file(
  cmake/SciRooPlotConfig.cmake
  "${INSTALL_STAGE}/SciRooPlotConfig.cmake"
  INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/SciRooPlot
)
install(
  FILES
    "${INSTALL_STAGE}/SciRooPlotConfig.cmake"
    "cmake/SciRooPlotHelpers.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/SciRooPlotConfigVersion.cmake"
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/SciRooPlot
)
install(
  EXPORT SciRooPlotTargets
  NAMESPACE SciRooPlot::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/SciRooPlot
)
set(SCIROOPLOT_INSTALL_DATA_DIR ${CMAKE_INSTALL_DATAROOTDIR}/scirooplot)
install(
  DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/templates ${SCIROOPLOT_BUILD_DATA_DIR}/ExampleData
  DESTINATION ${SCIROOPLOT_INSTALL_DATA_DIR}
  PATTERN ".*" EXCLUDE
  PATTERN "__pycache__" EXCLUDE
)
set(SCIROOPLOT_PYTHONPATH_DIR "${SCIROOPLOT_PYTHON_DIR}")
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/packaging/env.sh.in
  ${INSTALL_STAGE}/env.sh
  @ONLY
)
install(
  FILES ${INSTALL_STAGE}/env.sh
  DESTINATION ${SCIROOPLOT_INSTALL_DATA_DIR}
)
install(
  DIRECTORY include/
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
  PATTERN ".*" EXCLUDE
)
install(
  TARGETS ${ALL_TARGETS}
  EXPORT SciRooPlotTargets
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
if(BUILD_PYTHON_BINDINGS)
  install(
    TARGETS SciRooPlotPython
    LIBRARY DESTINATION ${SCIROOPLOT_PYTHON_DIR}
  )
  install(
    FILES ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/SciRooPlot.py
    DESTINATION ${SCIROOPLOT_PYTHON_DIR}
  )
  install(
    DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/python/SciRooPlot-stubs
    DESTINATION ${SCIROOPLOT_PYTHON_DIR}
  )
endif()
install(CODE [[
  message(STATUS "---------------------------------------------------------------------------------------------")
  message(STATUS "IMPORTANT: To use SciRooPlot you have to put the following line into your .bashrc or .zshrc")
  message(STATUS "source \"${CMAKE_INSTALL_PREFIX}/share/scirooplot/env.sh\"")
  message(STATUS "---------------------------------------------------------------------------------------------")
]])

# the tests in tests/ (ctest -L <folder>): they run the programs of the build directory through the Python bindings
option(BUILD_TESTING "register the tests in tests/ with CTest" OFF)
option(SCIROOPLOT_EXTENDED_TESTS "also register the long tests of tests/extended (ctest -L extended, weekly)" OFF)
if(BUILD_TESTING AND BUILD_PYTHON_BINDINGS)
  enable_testing()
  add_subdirectory(tests)
elseif(BUILD_TESTING)
  message(WARNING "The tests need the Python bindings: none registered.")
endif()

# associate the remaining files for IDEs
add_custom_target(ProjectFiles SOURCES
    README.md
    docs/slides/slides.typ
    scripts/generateExampleData.C
    packaging/env.sh.in
    templates/skeleton/DefinePlots.py
    templates/skeleton/DefinePlots.cpp
    templates/example/DefinePlots.py
    templates/example/DefinePlots.cpp
)
