# Writes the version srp reports (srp info) into a header, run at every build (cmake -P): git describe of the source tree, the release
# with "+dev" for a build after its tag (as the docs built from master name it). The header is rewritten only when its contents change,
# so an unchanged version recompiles nothing.
# A source tree that is not a repository of its own (a copy inside another repository) gets the release.
# usage: cmake -DSOURCE_DIR=<dir> -DVERSION=<x.y.z> -DOUTPUT=<header> -P GitVersion.cmake
execute_process(
  COMMAND git rev-parse --show-toplevel
  WORKING_DIRECTORY ${SOURCE_DIR}
  OUTPUT_VARIABLE GIT_TOPLEVEL
  OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_QUIET
)
file(REAL_PATH "${SOURCE_DIR}" SOURCE_REAL_PATH)
set(GIT_DESCRIBE_RESULT 1)
if(GIT_TOPLEVEL)
  file(REAL_PATH "${GIT_TOPLEVEL}" GIT_TOPLEVEL)
endif()
if(GIT_TOPLEVEL STREQUAL SOURCE_REAL_PATH)
  execute_process(
    COMMAND git describe --tags --always --dirty
    WORKING_DIRECTORY ${SOURCE_DIR}
    OUTPUT_VARIABLE GIT_DESCRIBE
    RESULT_VARIABLE GIT_DESCRIBE_RESULT
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
  )
endif()
if(NOT GIT_DESCRIBE_RESULT EQUAL 0 OR GIT_DESCRIBE STREQUAL "")
  set(GIT_DESCRIBE "v${VERSION}")
endif()
set(DISPLAY_VERSION "${VERSION}")
string(FIND "${GIT_DESCRIBE}" "v${VERSION}-" AFTER_TAG)
if(AFTER_TAG EQUAL 0)
  string(APPEND DISPLAY_VERSION "+dev")
endif()
set(CONTENTS "#define SCIROOPLOT_VERSION \"${DISPLAY_VERSION}\"\n#define SCIROOPLOT_GIT_DESCRIBE \"${GIT_DESCRIBE}\"\n")
if(EXISTS ${OUTPUT})
  file(READ ${OUTPUT} OLD_CONTENTS)
endif()
if(NOT CONTENTS STREQUAL "${OLD_CONTENTS}")
  file(WRITE ${OUTPUT} "${CONTENTS}")
endif()
