#!/bin/sh
# Host tests for code that does not need Qt (magnetometer calibration, WMM).
# Usage: VarioQt/tests/run-tests.sh   (needs g++ and Eigen 3 in /usr/include/eigen3)
set -e
cd "$(dirname "$0")"
OUT=${TMPDIR:-/tmp}/varioqt-tests
mkdir -p "$OUT"
g++ -O2 -std=c++11 -Wall -o "$OUT/wmm_test" wmm_test.cpp ../Utils/Wmm.cpp
g++ -O2 -std=c++11 -Wall -I/usr/include/eigen3 -o "$OUT/magfit_test" magfit_test.cpp ../Utils/MagCalibrationFit.cpp
"$OUT/wmm_test"
"$OUT/magfit_test"
