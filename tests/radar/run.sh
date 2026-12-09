#!/bin/sh
# Compile Sky_Forge_Radar.pde against stand-in Processing classes and run RadarTest.
# Needs a JDK (javac) and python3. From the repo root: sh tests/radar/run.sh
set -e
here=$(cd "$(dirname "$0")" && pwd)
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
python3 "$here/pde_to_java.py" "$here/../../Source Codes/Sky_Forge_Radar.pde" "$out/Sky_Forge_Radar.java"
javac -Xlint:all -Werror -d "$out" "$here"/stubs/processing/core/*.java "$here"/stubs/processing/serial/*.java \
  "$out/Sky_Forge_Radar.java" "$here/RadarTest.java"
java -cp "$out" RadarTest
