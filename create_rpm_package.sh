#!/usr/bin/env bash
set -e

cmake -B build-rpm -DCMAKE_BUILD_TYPE=Release
cmake --build build-rpm -j"$(nproc)"
rm -f build-rpm/*.rpm
cpack --config build-rpm/CPackConfig.cmake -G RPM -B build-rpm
