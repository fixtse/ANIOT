# P7 · Prueba de actualización y recuperación

Objetivo común en las dos plataformas. Instalar por USB la versión 1.0.0, actualizar por radio a 2.0.0 y probar una 3.0.0 que falla deliberadamente antes de confirmar. El resultado esperado tras la reversión es **2.0.0**.

| Versión | Instalación | Comportamiento |
|---|---|---|
| v1 | USB con cargador y mapa de flash | Base de la prueba |
| v2 | OTA en modo de prueba | Si arranca la comunicación, confirma la nueva imagen |
| v3 | OTA en modo de prueba | Simula fallo y solicita reinicio sin confirmar la nueva imagen |

El autodiagnóstico de estas aplicaciones comprueba la conectividad. El ejemplo de fallo de ADC de la presentación es otra condición posible. No hace falta conectar el Sharp para P7.

## ESP-IDF · Wi-Fi y descarga HTTPS

1. Desde `p7_ota/espidf`, activa ESP-IDF 5.4.2 y ejecuta `idf.py set-target esp32` seguido de `idf.py menuconfig`. En **ANIOT OTA** configura una red de laboratorio de 2,4 GHz y una URL HTTPS fija que entregue directamente el binario, con certificado válido para su nombre y una autoridad admitida por el paquete de certificados de ESP-IDF. Guarda y sal.
2. Ejecuta `bash versiones.sh`. El script genera los directorios `build-v1`, `build-v2` y `build-v3` a partir del mismo sdkconfig. Define la versión del proyecto y activa el fallo solo en v3.
3. Graba la base con `idf.py -B build-v1 -DSDKCONFIG="$PWD/build-v1/sdkconfig" -DPROJECT_VER=1.0.0 -p /dev/ttyUSB0 flash monitor`. Comprueba en consola la versión 1.0.0 y la petición de actualización.
4. Sirve **solo** `build-v2/p7_ota.bin` en la URL configurada. Escribe `u` y pulsa Intro en el monitor. Tras reiniciar, comprueba la versión y el mensaje de confirmación. Si la red falla al arrancar en prueba, la aplicación también solicitará la reversión.
5. Sustituye el archivo servido por `build-v3/p7_ota.bin`, evita una respuesta en caché y vuelve a enviar `u`. Debe aparecer 3.0.0, el fallo, otro reinicio y finalmente 2.0.0. Retira la v3 del servidor.

La [tabla de particiones](espidf/partitions.csv) reserva una imagen de fábrica y dos áreas OTA de 1344 KiB cada una. La descarga rechaza otro nombre de proyecto o una versión idéntica. Esto no impone un orden de versiones ni habilita Secure Boot. El primer arranque de prueba lo gestiona el cargador con rollback habilitado.

**Privacidad.** El binario y sdkconfig incluyen la configuración Wi-Fi. Usa credenciales desechables de laboratorio y un servidor privado con acceso restringido. No publiques los binarios, credenciales ni claves. HTTPS valida el servidor de descarga, pero no sustituye la firma del firmware. No se programan eFuses.

## Zephyr · MCUmgr sobre Bluetooth LE y MCUboot

Usa el entorno y la variable `LAB` de la [guía principal](../README.md). Desde el espacio de trabajo west, crea una clave privada de laboratorio **una sola vez**. Consérvala fuera del repositorio. Todas las versiones deben usar la misma clave.

```bash
umask 077
export ANIOT_KEY="$HOME/aniot-ota-ec256.pem"
if [ ! -e "$ANIOT_KEY" ]; then
    imgtool keygen -k "$ANIOT_KEY" -t ecdsa-p256
fi
bash "$LAB/compilar-zephyr.sh"
B="$LAB/build-zephyr"
west flash -d "$B/p7_ota-v1"
```

El script también genera P1–P6. En P7 usa sysbuild para crear MCUboot y la aplicación. La primera grabación incluye el cargador. El firmware posterior se instala sin sustituir el cargador. No utilices la clave pública de ejemplo de MCUboot como identidad de despliegue.

1. Abre la consola y comprueba el anuncio BLE **ANIOT-OTA**. En un teléfono o equipo con un cliente SMP compatible con MCUmgr, conecta al dispositivo y consulta la lista de imágenes.
2. Carga `p7_ota-v2/zephyr/zephyr/zephyr.signed.bin` bajo el directorio `$B`. Elige **Test** para la imagen secundaria y después **Reset**. No marques la versión como permanente desde el cliente.
3. Espera al arranque y vuelve a consultar las imágenes. La aplicación debe haber confirmado la v2 al inicializar BLE y comenzar a anunciarse.
4. Repite con `p7_ota-v3/zephyr/zephyr/zephyr.signed.bin`. Selecciona de nuevo **Test** y **Reset**. Tras el fallo deliberado, MCUboot debe recuperar la v2 en el siguiente arranque. Comprueba el número de versión por consola y el estado de la imagen activa.
5. Para comprobar las firmas en el ordenador, antes de transferir:

```bash
for v in 1 2 3; do
    imgtool verify -k "$ANIOT_KEY" "$B/p7_ota-v$v/zephyr/zephyr/zephyr.signed.bin"
done
```

**Límites de la demostración.** Las áreas primaria y secundaria de la DevKitC tienen 1344 KiB cada una. MCUboot usa intercambio por movimiento y reserva parte del área para metadatos y movimiento. La imagen para OTA es la firmada normal, nunca la preconfirmada. El servicio SMP del laboratorio no exige emparejamiento. Úsalo en un entorno controlado. La verificación ECDSA de la aplicación no protege por sí sola el cargador frente a reemplazo físico. No hay política anti-rollback por contador de seguridad.

## Registro de la demostración

| Evidencia | ESP-IDF | Zephyr |
|---|---|---|
| v1 en consola | Pendiente | Pendiente |
| v2 instalada y confirmada | Pendiente | Pendiente |
| v3 arranca y falla | Pendiente | Pendiente |
| v2 recuperada tras reiniciar | Pendiente | Pendiente |
| Tiempo desde el fallo hasta recuperar servicio | Pendiente | Pendiente |

Referencias: [OTA de ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32/api-reference/system/ota.html), [MCUboot](https://docs.mcuboot.com/design.html) y [MCUmgr en Zephyr](https://docs.zephyrproject.org/latest/services/device_mgmt/index.html).
