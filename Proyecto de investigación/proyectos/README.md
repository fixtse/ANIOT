# Laboratorio ANIOT · ESP-IDF y Zephyr en ESP32

Siete prácticas, cada una con dos aplicaciones de firmware. Son proyectos de laboratorio separados de la presentación. Cada aplicación reemplaza a la anterior al grabarla. Mantén la carpeta completa porque P3 de ESP-IDF comparte el controlador de P4.

| Bloque | Práctica | Espressif | Zephyr | Qué observar |
|---|---|---|---|---|
| Entorno | P1 · GPIO | [main.c](p1_gpio/espidf/main/main.c) | [main.c](p1_gpio/zephyr/src/main.c) · [overlay](p1_gpio/zephyr/app.overlay) | LED y consola alternan cada 500 ms |
| Concurrencia | P2 · Temporizador | [main.c](p2_timer/espidf/main/main.c) | [main.c](p2_timer/zephyr/src/main.c) | Intervalo y número de vencimientos |
| Concurrencia | P3 · Cola | [main.c](p3_cola/espidf/main/main.c) | [main.c](p3_cola/zephyr/src/main.c) | Temperatura y humedad reales recibidas por el consumidor |
| Adquisición | P4 · I²C | [main.c](p4_i2c/espidf/main/main.c) · [protocolo](p4_i2c/espidf/main/sht.c) | [main.c](p4_i2c/zephyr/src/main.c) · [overlay](p4_i2c/zephyr/app.overlay) | Lectura directa del SHTC3 en modo de bajo consumo |
| Adquisición | P5 · ADC | [componente Sharp](p5_adc/espidf/components/sharp_sensor/sharp_sensor.c) · [consumidor](p5_adc/espidf/main/main.c) | [main.c](p5_adc/zephyr/src/main.c) · [overlay](p5_adc/zephyr/app.overlay) | Tensión y distancia o aviso de fuera de rango |
| Energía | P6 · Reposo | [main.c](p6_consumo/espidf/main/main.c) | [main.c](p6_consumo/zephyr/src/main.c) | Reinicio en sueño profundo y continuidad en ligero |
| Actualización | P7 · OTA | [HTTPS](p7_ota/espidf/main/main.c) · [flash](p7_ota/espidf/partitions.csv) | [BLE](p7_ota/zephyr/src/main.c) · [MCUboot](p7_ota/zephyr/sysbuild.conf) | Instalar v2 y recuperar v2 al fallar v3 |

## Montaje

Placa de referencia **ESP32-DevKitC clásica, 4 MB de flash**, consola serie a 115200 bit/s, 8N1 y masa común. Los pines y el objetivo de compilación no corresponden a un ESP32-C3 o S3.

- P1 usa un LED externo. Conecta GPIO25 a una resistencia de 330 Ω, después al ánodo del LED y el cátodo a GND.
- P2, P6 y P7 solo necesitan la placa. Para OTA se requiere además Wi-Fi o un cliente BLE.
- P3 y P4 usan SHTC3 a 3,3 V, SDA en GPIO21 y SCL en GPIO22, dirección de 7 bits 0x70. Usa resistencias de polarización a 3,3 V si el módulo no las incorpora. El bus funciona a 100 kHz. Conviene empezar por P4 para comprobar el cableado.
- P5 usa la salida analógica del Sharp en GPIO34, ADC1 canal 6. Alimenta el modelo de sensor según su ficha. Verifica la tensión antes de conectarlo y adapta la señal si supera el rango admitido por el ESP32. No apliques 5 V al GPIO.

**Antes de grabar**, usa una placa de prácticas sin datos que quieras conservar. ESP-IDF y Zephyr emplean mapas de flash distintos. Si cambias de sistema, graba el proyecto completo por USB. Las imágenes OTA solo sirven dentro de su familia y con su cargador correspondiente.

## ESP-IDF 5.4.2

Activa el entorno de ESP-IDF. Desde esta carpeta, por ejemplo, para P1:

```bash
cd p1_gpio/espidf
idf.py set-target esp32
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

Sustituye el puerto por el de tu equipo. Para compilar los siete proyectos sin grabar, ejecuta `bash compilar-espidf.sh` desde la carpeta de proyectos. P7 requiere configuración adicional para conectarse. Usa `idf.py size` para examinar las secciones de cada aplicación.

Con una sonda JTAG compatible y el OpenOCD de Espressif configurado, abre `idf.py openocd` y luego `idf.py gdb` en otra terminal. En P1 detente en `app_main` y observa la variable `on` dentro del bucle. La consola UART por sí sola no proporciona JTAG.

## Zephyr 4.2.0

Entorno de referencia para Linux con Python 3.12, Git, compilador anfitrión, wget y xz. Usa una carpeta nueva. Define primero la ruta absoluta de estos proyectos en la misma terminal.

```bash
export LAB="$PWD"
mkdir -p "$HOME/aniot-zephyr"
cd "$HOME/aniot-zephyr"
python3 -m venv env
source env/bin/activate
pip install west 'cmake<4' ninja
west init --mr v4.2.0 ws
cd ws
west update hal_espressif mcuboot mbedtls tinycrypt zcbor picolibc segger
pip install -r zephyr/scripts/requirements-base.txt -r bootloader/mcuboot/scripts/requirements.txt
pip install 'esptool<5' imgtool
west blobs fetch hal_espressif
```

Instala el [SDK 0.17.2](https://github.com/zephyrproject-rtos/sdk-ng/releases/tag/v0.17.2) con herramientas de host y la cadena Xtensa del ESP32. Ejemplo para Linux x86-64 desde `ws`:

```bash
wget https://github.com/zephyrproject-rtos/sdk-ng/releases/download/v0.17.2/zephyr-sdk-0.17.2_linux-x86_64_minimal.tar.xz
tar xf zephyr-sdk-0.17.2_linux-x86_64_minimal.tar.xz
export ZEPHYR_SDK_INSTALL_DIR="$PWD/zephyr-sdk-0.17.2"
export ZEPHYR_TOOLCHAIN_VARIANT=zephyr
(cd "$ZEPHYR_SDK_INSTALL_DIR" && ./setup.sh -t xtensa-espressif_esp32_zephyr-elf -h)
```

Para P1–P6, ejecuta los comandos de west desde `ws`. Cambia P por el nombre de la práctica. Abre la consola serie después de grabar y ciérrala antes de volver a usar el puerto.

```bash
P=p1_gpio
west build -p always -b esp32_devkitc/esp32/procpu -d "build/$P" "$LAB/$P/zephyr"
west flash -d "build/$P"
python -m serial.tools.miniterm /dev/ttyUSB0 115200
```

Para depuración usa `west debug -d "build/$P"` con OpenOCD compatible con ESP32 y una sonda configurada para la placa. Detén P1 en `main`. Para memoria ejecuta `west build -d "build/$P" -t ram_report` o `rom_report`. Los informes estáticos no miden el máximo de pila en ejecución.

Para compilar todo, genera una clave de laboratorio una sola vez como indica la [guía OTA](p7_ota/README.md) y ejecuta `bash "$LAB/compilar-zephyr.sh"`. El script escribe en `$LAB/build-zephyr`. No graba la placa.

## Demostraciones y resultados esperados

1. **GPIO.** Cambia el pin en el código ESP-IDF y en el overlay Zephyr. En ambos casos comprueba la polaridad y la correspondencia con el LED físico.
2. **Temporizador.** Un aviso cada segundo. En ESP-IDF el callback de la tarea de temporizadores notifica a la tarea principal. En Zephyr el hilo espera el contador de vencimientos con `k_timer_status_sync`. Para comprobar la acumulación, retrasa el consumidor 3 s y observa `avisos`. El intervalo impreso mide el despertar del consumidor, no la latencia exacta de interrupción.
3. **Cola.** El productor envía dos float y espera 2 s después del envío. La cola admite cinco estructuras. Añade una espera de 15 s antes del primer consumo y comprueba con el depurador cómo se bloquea el sexto envío. No se encolan errores del sensor.
4. **I²C.** ESP-IDF envía los comandos del SHTC3 y verifica los dos CRC. Zephyr obtiene los dos canales de una sola adquisición. Si falta el sensor, revisa dirección y resistencias y reinicia. P4 se centra en el sensor concreto. La consola de exploración genérica está en la práctica original del repositorio.
5. **ADC.** Cada segundo se promedian 16 conversiones. El componente de P5 se adapta a ESP-IDF 5.4.2 con `esp_timer_stop`, que no espera una lectura en curso. Zephyr despierta al hilo con un semáforo binario. Ambos interpolan 1/distancia entre 200 mV (30 cm) y 1325 mV (4 cm). Prueba también 199 y 1326 mV como entradas matemáticas fuera de rango. La conversión a mV depende del controlador y de la calibración real.
6. **Consumo.** Por defecto cada arranque espera 1 s y programa 5 s de sueño profundo. La consola debe volver a mostrar el arranque. Para sueño ligero usa los comandos siguientes. El contador de reanudaciones debe crecer sin reiniciar. En Zephyr la política de energía elige el estado y la HAL de Espressif programa el despertar. Verifica el estado con corriente y causa de despertar, no solo por el tiempo transcurrido.
7. **OTA.** Sigue la [secuencia de instalación, fallo y recuperación](p7_ota/README.md).

### P6 en sueño ligero

ESP-IDF desde `p6_consumo/espidf`:

```bash
idf.py -DLIGHT_SLEEP=ON build
idf.py -p /dev/ttyUSB0 flash monitor
# Para volver al modo profundo, recompilar con -DLIGHT_SLEEP=OFF y grabar.
```

Zephyr desde `ws`:

```bash
west build -p always -b esp32_devkitc/esp32/procpu -d build/light "$LAB/p6_consumo/zephyr" -- -DEXTRA_CONF_FILE=light.conf
west flash -d build/light
```

Para comparar consumo, registra al menos 30 ciclos con idéntica alimentación, radio y periféricos. Separa el consumo del adaptador USB y de los LED si mides el módulo. Calcula la carga por ciclo integrando la corriente y divide por la duración para obtener la media.

## Alcance de la comprobación

Los 14 destinos se compilaron para ESP32 clásico con ESP-IDF 5.4.2 y Zephyr 4.2.0. También se compilaron ambas variantes de P6. La compilación no verifica el cableado, los sensores, las temporizaciones, la corriente, JTAG ni la recuperación OTA en placa. Las observaciones anteriores son criterios de ensayo.

Referencias de implementación: [ESP-IDF 5.4.2](https://github.com/espressif/esp-idf/tree/v5.4.2/examples), [DevKitC de Zephyr 4.2.0](https://github.com/zephyrproject-rtos/zephyr/tree/v4.2.0/boards/espressif/esp32_devkitc), [controlador SHTCx](https://github.com/zephyrproject-rtos/zephyr/tree/v4.2.0/drivers/sensor/sensirion/shtcx), [ejemplos de consumo](https://github.com/zephyrproject-rtos/zephyr/tree/v4.2.0/samples/boards/espressif) y [servidor SMP](https://github.com/zephyrproject-rtos/zephyr/tree/v4.2.0/samples/subsys/mgmt/mcumgr/smp_svr).
