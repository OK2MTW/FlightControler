#!/bin/sh
# Překlad a spuštění letových scénářů (g++). Parametry: [scenar] [--sat 2000] [--scale 1.015] [--gain 0.4] [--truth]
cd "$(dirname "$0")/../../firmware" || exit 1
g++ -O2 -std=gnu++17 -fpermissive -w -o "${TMPDIR:-/tmp}/stabsim.exe" ../tools/stab-sim/sim.cpp stabilizer.cpp attitude_filter.cpp failsafe.cpp altitude_limit.cpp selfcheck.cpp gimbal_cal.cpp accel_cal.cpp mag_cal.cpp landing.cpp autotrim.cpp beeper.cpp flight_phase.cpp ahrs.cpp crsf.cpp && "${TMPDIR:-/tmp}/stabsim.exe" "$@"
