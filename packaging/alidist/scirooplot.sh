package: SciRooPlot
version: "%(short_hash)s"
tag: master
source: https://github.com/SciRooPlot/SciRooPlot.git
license: GPL-3.0-or-later
requires:
  - "GCC-Toolchain:(?!osx)"
  - ROOT
  - boost
  - fmt
  - Python
build_requires:
  - CMake
  - ninja
  - alibuild-recipe-tools
prepend_path:
  ROOT_INCLUDE_PATH: "$SCIROOPLOT_ROOT/include"
---
#!/bin/bash -e
# pybind11 has no alidist recipe: CMake fetches it from GitHub, so the build needs network
cmake "$SOURCEDIR" -G Ninja                                     \
      -DCMAKE_INSTALL_PREFIX="$INSTALLROOT"                     \
      -DCMAKE_INSTALL_LIBDIR=lib                                \
      ${CMAKE_BUILD_TYPE:+-DCMAKE_BUILD_TYPE="$CMAKE_BUILD_TYPE"}

cmake --build . -- ${JOBS:+-j$JOBS} install

# Modulefile
MODULEDIR="$INSTALLROOT/etc/modulefiles"
MODULEFILE="$MODULEDIR/$PKGNAME"
mkdir -p "$MODULEDIR"

alibuild-generate-module --bin --lib --cmake --root > "$MODULEFILE"

cat >> "$MODULEFILE" <<EoF
setenv SCIROOPLOT_ROOT \$PKG_ROOT
setenv SciRooPlot_ROOT \$PKG_ROOT
setenv SCIROOPLOT_BIN \$PKG_ROOT/bin
setenv SCIROOPLOT_LIB \$PKG_ROOT/lib
setenv SCIROOPLOT_DATA_DIR \$PKG_ROOT/share/scirooplot
setenv SCIROOPLOT_ENV \$PKG_ROOT/share/scirooplot/env.sh
puts stderr {For SciRooPlot tab completion: source \$SCIROOPLOT_ENV}
EoF

PYTHON_SITE_DIR=$(cd "$INSTALLROOT" && compgen -G "lib/python*/site-packages" | head -1)
if [[ -n $PYTHON_SITE_DIR ]]; then
  echo "prepend-path PYTHONPATH \$PKG_ROOT/$PYTHON_SITE_DIR" >> "$MODULEFILE"
fi
