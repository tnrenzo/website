#!/usr/bin/env bash
set -e pipefail

git clone https://github.com/emscripten-core/emsdk.git
cd emsdk

./emsdk install 7.0.0

./emsdk activate 7.0.0
