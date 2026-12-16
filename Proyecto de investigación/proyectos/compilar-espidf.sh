#!/usr/bin/env bash
set -eu
root=$(cd "$(dirname "$0")" && pwd)
for app in "$root"/p[1-7]_*/espidf; do
    (cd "$app" && IDF_TARGET=esp32 idf.py build)
done
