# Writes the version srp reports (srp info) into a header, run at every build (cmake -P): git describe of the source tree, the release
# with "+dev" for a build after its tag (as the docs built from master name it). The header is rewritten only when its contents change,
# so an unchanged version recompiles nothing.
# usage: cmake -DSOURCE_DIR=<dir> -DVERSION=<x.y.z> -DOUTPUT=<header> -P GitVersion.cmake
execute_process(
  COMMAND git describe --tags --always --dirty
  WORKING_DIRECTORY ${SOURCE_DIR}
  OUTPUT_VARIABLE GIT_DESCRIBE
  RESULT_VARIABLE GIT_DESCRIBE_RESULT
  OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_QUIET
)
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
