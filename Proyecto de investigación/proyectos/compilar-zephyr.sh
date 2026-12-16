#!/usr/bin/env bash
# Ejecutar dentro del workspace west, con el entorno virtual activado.
set -eu
root=$(cd "$(dirname "$0")" && pwd)
build="$root/build-zephyr"
board=esp32_devkitc/esp32/procpu
for app in "$root"/p[1-7]_*/zephyr; do
    name=$(basename "$(dirname "$app")")
    if [[ "$name" != p7_ota ]]; then
        west build -p always -b "$board" -d "$build/$name" "$app"
    else
        : "${ANIOT_KEY:?Define ANIOT_KEY con la ruta absoluta de la clave ECDSA P-256}"
        [[ -s "$ANIOT_KEY" && "$ANIOT_KEY" = /* ]] || exit 1
        for version in 1 2 3; do
            args=()
            if [[ "$version" != 1 ]]; then
                args+=("-Dzephyr_EXTRA_CONF_FILE=$app/v$version.conf")
            fi
            west build -p always --sysbuild -b "$board" -d "$build/$name-v$version" "$app" -- \
                "-DSB_CONFIG_BOOT_SIGNATURE_KEY_FILE=\"$ANIOT_KEY\"" "${args[@]}"
        done
    fi
done
