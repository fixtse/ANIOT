#!/usr/bin/env bash
# Usar tras idf.py menuconfig. Mantiene el sdkconfig original.
set -eu
cd "$(dirname "$0")"
[[ -s sdkconfig ]] || { echo "Ejecuta idf.py menuconfig primero"; exit 1; }
for n in 1 2 3; do
    out="$PWD/build-v$n"
    mkdir -p "$out"
    sed '/CONFIG_ANIOT_FAIL_TRIAL/d' sdkconfig > "$out/sdkconfig"
    if [[ $n == 3 ]]; then echo CONFIG_ANIOT_FAIL_TRIAL=y >> "$out/sdkconfig"; fi
    idf.py -B "$out" -DSDKCONFIG="$out/sdkconfig" -DPROJECT_VER="$n.0.0" build
done
