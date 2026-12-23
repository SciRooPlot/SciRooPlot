#!/usr/bin/env bash

# what the tests in tests/ need beside the build: the tests of the shell functions run in bash and in zsh; the output tests take
# screenshots with ImageMagick and drive the windows of modes show and spread with a window manager (openbox, xdotool, wmctrl,
# xwininfo, xclip for the clipboard); the tests of remote inputs serve their files with an XRootD server; programs with a
# decimal-comma locale need one (de_DE), the order of files under a locale another (en_US)

set -euxo pipefail

sudo apt-get install -y --no-install-recommends zsh imagemagick openbox xdotool wmctrl x11-utils xclip xrootd-server locales
sudo locale-gen de_DE.UTF-8 en_US.UTF-8
