# Zephyr como alternativa a FreeRTOS con ESP-IDF

**Análisis por capas funcionales de un nodo ESP32**

Grupo 7 · Arquitectura del Nodo IoT · Máster en Internet de las Cosas · UCM

¿Qué cambia al migrar un nodo que toma muestras, comunica resultados, duerme y actualiza su firmware?

<!-- Notas: Esta sección continúa la introducción sobre alternativas a FreeRTOS. Usamos el mismo hardware como referencia para aislar las decisiones de software. Cada bloque de código reúne líneas seleccionadas del laboratorio enlazado. La numeración indica las omisiones. Los fragmentos se leen en el contexto de la función original. -->

---

## ¿Qué comparamos en el mismo ESP32?

**Espressif** integra el núcleo FreeRTOS con los controladores y las herramientas de ESP-IDF. **Zephyr** reúne su propio núcleo, controladores y herramientas para distintas familias de placas.

| Bloque funcional | Prácticas | Pregunta |
|---|---|---|
| 1. Entorno y depuración | P1 | ¿Cómo se configura y se prueba la placa? |
| 2. Concurrencia y temporizadores | P2 y P3 | ¿Cuándo se mide y quién recibe el dato? |
| 3. Buses y sensores | P4 y P5 | ¿Cómo se obtiene una magnitud física? |
| 4. Consumo energético | P6 | ¿Qué conserva el nodo al dormir? |
| 5. Actualizaciones OTA | P7 | ¿Cómo se recupera si falla una versión? |

Los [14 proyectos](proyectos/README.md) compilaron para ESP32 clásico con ESP-IDF 5.4.2 y Zephyr 4.2.0. Queda pendiente su validación en placa.

<!-- Notas: Los cinco bloques describen funciones del nodo. P1 a P7 identifican laboratorios independientes, cada uno con dos implementaciones. Los extractos muestran líneas seleccionadas del archivo enlazado y omiten el resto. -->

---

## Bloque 1. Entorno y depuración

**P1 · ¿Cómo hacemos parpadear el mismo LED en las dos plataformas?**

El primer paso consiste en identificar la placa, compilar el firmware y comprobar que el programa controla el pin correcto.

- **ESP-IDF** selecciona el chip ESP32. En P1, el programa indica directamente qué pin debe activar.
- **Zephyr** selecciona una placa y un núcleo. Devicetree describe dónde está conectado el LED y el programa lo busca por su nombre.

**Prueba en placa.** El LED de GPIO25 debe cambiar de estado cada 500 ms. Si la consola cambia y el LED permanece apagado, conviene revisar el pin, la polaridad y el cableado.

<!-- Notas: GPIO es un pin digital de propósito general. Ambos entornos usan CMake y Kconfig. Kconfig decide qué funciones incluir. En Zephyr, Devicetree describe el hardware y un overlay adapta la descripción al montaje. -->

---

## Del proyecto al primer punto de ruptura

**Bloque 1 · Entorno y depuración · P1**

| Paso | Espressif · ESP-IDF | Zephyr |
|---|---|---|
| Preparar | Instalar ESP-IDF y activar su entorno con export.sh | Instalar west, inicializar el espacio de trabajo, ejecutar west update y preparar el SDK |
| Elegir destino | `idf.py set-target esp32` | `west build -b esp32_devkitc/esp32/procpu .` |
| Compilar y grabar | `idf.py build flash monitor` | `west build` y `west flash`. Abrir una consola serie |
| Depurar | `idf.py openocd` y `idf.py gdb` en otra terminal | `west debug` con el adaptador y el controlador de depuración configurados |

**Prueba común.** Detener la ejecución en `app_main()` o `main()`, inspeccionar una variable y seguir el cambio de `on` en el bucle del LED.

<!-- Notas: La DevKitC es un ejemplo de destino, no una identificación de la placa del grupo. ESP-IDF selecciona el chip. Zephyr concreta placa, SoC y núcleo. En ambos casos hay que verificar la sonda JTAG, el cableado, el OpenOCD compatible con Espressif y el ELF de la compilación. La consola serie por sí sola no permite detener la CPU. -->

---

## El mismo LED en GPIO25

**Bloque 1 · Entorno y depuración · P1**

Las dos aplicaciones alternan el LED externo cada 500 ms y escriben su estado en la consola.

**ESP-IDF** · [P1 / main.c · L8, 10, 12](proyectos/p1_gpio/espidf/main/main.c#L8)

```c
ESP_ERROR_CHECK(gpio_set_direction(GPIO_NUM_25, GPIO_MODE_OUTPUT));
ESP_ERROR_CHECK(gpio_set_level(GPIO_NUM_25, on));
vTaskDelay(pdMS_TO_TICKS(500));
```

**Zephyr** · [P1 / main.c · L4, 13–16, 18](proyectos/p1_gpio/zephyr/src/main.c#L4)

```c
static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
if (gpio_pin_set_dt(&led, on)) {
    printk("Error GPIO\n");
    return 1;
}
k_msleep(500);
```

**Conclusión del bloque.** ESP-IDF escribe un nivel en un pin concreto. Zephyr escribe un estado lógico y toma el pin y la polaridad del [overlay de P1](proyectos/p1_gpio/zephyr/app.overlay#L5).

<!-- Notas: Mostrar GPIO_ACTIVE_HIGH en el overlay. Si el LED pasa a ser activo en bajo, se cambia esa propiedad. En esta versión de ESP-IDF habría que invertir el nivel en C. Abrir el bucle y observar on en el depurador. -->

---

## Bloque 2. Concurrencia y temporizadores

**P2 y P3 · ¿Qué pasa si el nodo produce datos más rápido de lo que puede procesarlos?**

Un temporizador indica que ha llegado el momento de trabajar. Una tarea o hilo realiza el trabajo. Una cola conserva los resultados hasta que otra tarea pueda recogerlos.

- **P2 cuenta avisos.** Si pasan tres periodos, el consumidor puede averiguar cuántos vencimientos se acumularon.
- **P3 guarda medidas.** Si llegan tres lecturas, el consumidor necesita recuperar tres pares de temperatura y humedad.

**Diferencia clave.** ESP-IDF combina un temporizador de Espressif con notificaciones de FreeRTOS. En Zephyr el propio temporizador mantiene el contador.

<!-- Notas: P2 y P3 son programas separados. P2 permite estudiar el tiempo sin conectar un sensor. P3 añade el SHTC3 y separa el productor del consumidor. En este bloque se explica el transporte de la muestra. El siguiente explica cómo se obtiene. -->

---

## ¿Cómo se cuentan los vencimientos?

**Bloque 2 · Concurrencia y temporizadores · P2**

Los dos relojes vencen cada segundo. El consumidor imprime el número de avisos y el intervalo entre despertares.

**ESP-IDF** · [P2 / main.c · L8, 20, 22](proyectos/p2_timer/espidf/main/main.c#L8)

```c
xTaskNotifyGive((TaskHandle_t)arg); // ESP_TIMER_TASK, fuera de interrupción
ESP_ERROR_CHECK(esp_timer_start_periodic(timer, 1000000));
unsigned n = ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
```

**Zephyr** · [P2 / main.c · L4, 9, 11](proyectos/p2_timer/zephyr/src/main.c#L4)

```c
K_TIMER_DEFINE(reloj, NULL, NULL);
k_timer_start(&reloj, K_SECONDS(1), K_SECONDS(1));
unsigned n = k_timer_status_sync(&reloj);
```

ESP-IDF usa una función que notifica a la tarea. Zephyr deja que el temporizador cuente los vencimientos y el hilo consulte directamente ese contador.

<!-- Notas: En ESP-IDF, 1 000 000 se expresa en microsegundos. En Zephyr los dos argumentos indican el primer retraso y el periodo. Retrasar al consumidor tres segundos y observar si avisos supera uno. El intervalo impreso incluye el tiempo de planificación. -->

---

## Hilos, prioridades y memoria

**Bloque 2 · Concurrencia y temporizadores · P3**

| Decisión | ESP-IDF con FreeRTOS | Zephyr |
|---|---|---|
| Crear el productor | P3 llama a `xTaskCreate` con 3072 bytes de pila y prioridad 5 | `K_THREAD_DEFINE` o `k_thread_create` con pila y objeto de hilo |
| Asignar prioridad | Un número mayor tiene preferencia | Un valor menor tiene preferencia. Los valores negativos corresponden a hilos cooperativos |
| Reservar memoria | P3 crea la cola dinámicamente. Existe `xQueueCreateStatic` | `K_MSGQ_DEFINE` reserva la cola al compilar. También existe asignación dinámica |
| Proteger datos | Mutex de FreeRTOS o sección crítica breve | `k_mutex` entre hilos o protección apta para interrupciones |

**Criterio de migración.** Conservar el orden de ejecución que necesita la aplicación y comprobar el margen de pila bajo carga.

<!-- Notas: Copiar la prioridad 5 puede invertir el orden relativo entre productor y consumidor. La pila de xTaskCreate en ESP-IDF se expresa en bytes. En Zephyr pueden intervenir alineación y protección de memoria. Una espera de E/S no debe prolongar una sección crítica. -->

---

## ¿Qué ocurre con la sexta muestra?

**Bloque 2 · Concurrencia y temporizadores · P3**

Las dos colas guardan cinco copias de la misma estructura de temperatura y humedad.

**ESP-IDF** · [P3 / main.c · L7, 24, 31–32](proyectos/p3_cola/espidf/main/main.c#L7)

```c
typedef struct { float temperature, humidity; } sample_t;
q = xQueueCreate(5, sizeof(sample_t));
if (xQueueReceive(q, &s, portMAX_DELAY) == pdPASS)
    printf("T=%.1f C HR=%.1f %%\n", s.temperature, s.humidity);
```

**Zephyr** · [P3 / main.c · L4–5, 33–34](proyectos/p3_cola/zephyr/src/main.c#L4)

```c
typedef struct { float temperature, humidity; } sample_t;
K_MSGQ_DEFINE(q, sizeof(sample_t), 5, 4);
if (!k_msgq_get(&q, &s, K_FOREVER))
    printk("T=%.1f C HR=%.1f %%\n", (double)s.temperature, (double)s.humidity);
```

ESP-IDF reserva la cola al ejecutar `xQueueCreate`. Zephyr la reserva al compilar. Con las cinco posiciones ocupadas, ambos productores esperan hasta que el consumidor retire una muestra.

<!-- Notas: Seguir el envío en ESP-IDF, línea 17, y en Zephyr, línea 22. Retrasar el primer consumo 15 s. Con lecturas correctas, el sexto envío se bloquea. La muestra ya leída queda en el productor y el siguiente ciclo empieza más tarde. -->

---

## El tiempo de lectura se suma a la espera

**Bloque 2 · Concurrencia y temporizadores · P3**

Ambos productores esperan dos segundos después de intentar entregar la muestra del SHTC3.

**ESP-IDF** · [P3 / main.c · L15–18](proyectos/p3_cola/espidf/main/main.c#L15)

```c
esp_err_t rc = sht_read(&s.temperature, &s.humidity);
if (rc) printf("SHTC3: %s\n", esp_err_to_name(rc));
else xQueueSend(q, &s, portMAX_DELAY);
vTaskDelay(pdMS_TO_TICKS(2000));
```

**Zephyr** · [P3 / main.c · L19–24](proyectos/p3_cola/zephyr/src/main.c#L19)

```c
if (rc) printk("SHTC3 error=%d\n", rc);
else {
    sample_t s = {sensor_value_to_double(&t), sensor_value_to_double(&h)};
    k_msgq_put(&q, &s, K_FOREVER);
}
k_sleep(K_SECONDS(2));
```

Si leer y enviar lleva 80 ms, los inicios serían 0,00 s, 2,08 s y 4,16 s. Un temporizador periódico como el de P2 permitiría programarlos para 0,00 s, 2,00 s y 4,00 s.

<!-- Notas: Los 80 ms son ilustrativos. La espera en una cola llena también alarga el ciclo. Comparar con vTaskDelayUntil de la práctica original. El temporizador periódico evita acumular el tiempo de trabajo, pero no garantiza una latencia nula. -->

---

## ¿Qué se conserva cuando el consumidor se retrasa?

**Bloque 2 · Concurrencia y temporizadores · P2 y P3**

| Ensayo propuesto | ESP-IDF | Zephyr |
|---|---|---|
| P2 · Retrasar la consulta del reloj | La tarea recupera el número de notificaciones | El hilo recupera el número de vencimientos |
| P3 · Retrasar el primer consumo 15 s | La sexta muestra espera en el productor al llenarse la cola | El productor también se bloquea hasta que quede espacio |

**Conclusión del bloque.** Un contador permite saber cuántas veces venció el reloj. Para recuperar los valores de cada lectura hace falta almacenar las muestras. En ambos laboratorios, una cola llena puede retrasar la siguiente adquisición.

<!-- Notas: El ensayo de P3 supone lecturas correctas y un consumidor detenido mientras el productor sigue activo. El productor no descarta la sexta muestra, pero ya no puede iniciar otra medida mientras espera. -->

---

## Bloque 3. Buses serie y adquisición de sensores

**P4 y P5 · ¿Cómo se convierte una señal en una medida útil?**

El nodo recibe dos tipos de entrada. La diferencia determina qué trabajo realiza el controlador y qué cálculos corresponden a la aplicación.

| | P4 · Sensor digital SHTC3 | P5 · Sensor analógico Sharp |
|---|---|---|
| Entrada | Bytes recibidos por el bus I²C | Tensión en GPIO34 |
| Procesamiento | Interpretar y validar la respuesta | Digitalizar, promediar y convertir a milivoltios |
| Resultado | Temperatura y humedad | Distancia estimada en centímetros |

**Al migrar**, Zephyr puede asumir el protocolo del SHTC3 mediante su controlador. La curva que convierte milivoltios en distancia sigue siendo responsabilidad de la aplicación.

<!-- Notas: I²C comunica varios dispositivos mediante dos líneas. Un ADC es un conversor analógico-digital. El SHTC3 ya proporciona datos digitales. El Sharp entrega una tensión que el ESP32 debe interpretar. -->

---

## El SHTC3 usa la misma dirección I²C

**Bloque 3 · Buses y sensores · P4**

Los dos laboratorios usan el bus I²C a 100 kHz, SDA en GPIO21, SCL en GPIO22 y la dirección de siete bits 0x70.

**ESP-IDF** · [P4 / sht.c · L53, 57–58](proyectos/p4_i2c/espidf/main/sht.c#L53)

```c
.i2c_port = I2C_NUM_0, .sda_io_num = 21, .scl_io_num = 22,
.dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = 0x70,
.scl_speed_hz = 100000
```

**Zephyr** · [P4 / app.overlay · L4–6](proyectos/p4_i2c/zephyr/app.overlay#L4)

```dts
compatible = "sensirion,shtc3", "sensirion,shtcx";
reg = <0x70>;
measure-mode = "low-power";
```

ESP-IDF configura bus y dispositivo en C. Zephyr hereda los pines y la frecuencia de la placa y declara el modelo y el modo de medida en Devicetree.

<!-- Notas: Mostrar que 0x70 identifica el mismo sensor en ambos lados. En ESP-IDF el modo de bajo consumo se selecciona después, al enviar el comando. En Zephyr el controlador lee la propiedad measure-mode. -->

---

## Una adquisición entrega dos magnitudes

**Bloque 3 · Buses y sensores · P4**

El sensor devuelve temperatura y humedad juntas. Las dos aplicaciones descartan una lectura si se produce un error.

**ESP-IDF** · [P4 / sht.c · L33, 36, 41](proyectos/p4_i2c/espidf/main/sht.c#L33)

```c
rc = command(0x609c); // bajo consumo, temperatura primero, sin clock stretching
rc = i2c_master_receive(sht, data, sizeof(data), 50);
if (!valid(data) || !valid(data + 3)) return ESP_ERR_INVALID_CRC;
```

**Zephyr** · [P4 / main.c · L13–15](proyectos/p4_i2c/zephyr/src/main.c#L13)

```c
int rc = sensor_sample_fetch(dev);
if (!rc) rc = sensor_channel_get(dev, SENSOR_CHAN_AMBIENT_TEMP, &t);
if (!rc) rc = sensor_channel_get(dev, SENSOR_CHAN_HUMIDITY, &h);
```

El componente de Espressif envía el comando, recibe seis bytes y comprueba dos CRC. En Zephyr, el controlador SHTCx realiza el protocolo y la aplicación consulta los dos canales.

<!-- Notas: P3 reutiliza este trabajo. ESP-IDF llama a sht_read del laboratorio P4. Zephyr usa la misma API de sensores antes de construir el mensaje. El segundo sensor_channel_get consulta la adquisición anterior. -->

---

## ¿Dónde se ejecuta la lectura del ADC?

**Bloque 3 · Buses y sensores · P5**

Cada segundo se inicia una ráfaga de 16 lecturas. El contexto del temporizador determina dónde se puede realizar ese trabajo.

**ESP-IDF** · [P5 / sharp_sensor.c · L96–97, 117–118](proyectos/p5_adc/espidf/components/sharp_sensor/sharp_sensor.c#L96)

```c
.callback = sample_sensor,
.dispatch_method = ESP_TIMER_TASK,
ESP_RETURN_ON_ERROR(esp_timer_start_periodic(timer, SAMPLE_PERIOD_US),
                    TAG, "Error al arrancar el temporizador de muestreo");
```

**Zephyr** · [P5 / main.c · L6, 33, 35](proyectos/p5_adc/zephyr/src/main.c#L6)

```c
static void notify(struct k_timer *timer) { k_sem_give(&pending); }
k_sem_take(&pending, K_FOREVER);
int rc = measure(&mv);
```

En ESP-IDF, `sample_sensor` se ejecuta en la tarea de temporizadores. En Zephyr, el vencimiento ocurre en interrupción y el semáforo despierta al hilo que mide.

**El aviso cambia de significado.** En [ESP-IDF](proyectos/p5_adc/espidf/components/sharp_sensor/sharp_sensor.c#L63) el evento indica que la medida ya está disponible. En Zephyr el semáforo indica que toca medir.

<!-- Notas: La línea 5 de Zephyr limita el semáforo a un aviso pendiente. Varias señales pueden agruparse. Contrastar con P2, donde el hilo consulta el número de vencimientos. Una lectura larga en la tarea compartida de ESP-IDF puede retrasar otros temporizadores. -->

---

## De GPIO34 a milivoltios

**Bloque 3 · Buses y sensores · P5**

Ambos programas promedian 16 lecturas del canal 6 de ADC1 y redondean antes de convertir la media a milivoltios.

**ESP-IDF** · [P5 / sharp_sensor.c · L36, 40–41](proyectos/p5_adc/espidf/components/sharp_sensor/sharp_sensor.c#L36)

```c
const int mean = (sum + CONFIG_SHARP_ADC_SAMPLES / 2) / CONFIG_SHARP_ADC_SAMPLES;
ESP_RETURN_VOID_ON_ERROR(adc_cali_raw_to_voltage(calibration, mean, &adc_mv),
                         TAG, "Error al convertir la lectura a milivoltios");
```

**Zephyr** · [P5 / main.c · L17, 21–22](proyectos/p5_adc/zephyr/src/main.c#L17)

```c
rc = adc_read_dt(&adc, &seq);
*mv = (sum + 8) / 16;
return adc_raw_to_millivolts_dt(&adc, mv);
```

ESP-IDF pasa un objeto de calibración explícito. Zephyr combina la especificación del [canal ADC](proyectos/p5_adc/zephyr/app.overlay) con el controlador. Hay que contrastar ambos resultados con la misma tensión conocida.

<!-- Notas: La línea 36 usa CONFIG_SHARP_ADC_SAMPLES, configurado a 16. En Zephyr, sumar 8 antes de dividir entre 16 redondea una media positiva. No atribuir cualquier diferencia a la curva de distancia sin comprobar primero los milivoltios. -->

---

## ¿Qué distancia corresponde a 762,5 mV?

**Bloque 3 · Buses y sensores · P5**

Los dos puntos del componente Sharp son **200 mV a 30 cm** y **1325 mV a 4 cm**. El punto medio de tensión permite detectar una migración incorrecta.

| Modelo | Resultado teórico en el punto medio |
|---|---|
| Interpolación directa en centímetros | (30 + 4) / 2 = 17 cm |
| Interpolación de P5 sobre 1/distancia | 1 / (0,5 / 30 + 0,5 / 4) ≈ **7,06 cm** |

Por debajo de 200 mV o por encima de 1325 mV, P5 indica una lectura fuera de rango. Ambas implementaciones comprueban esos límites.

**Conclusión del bloque.** El protocolo del sensor digital cambia de lugar. La fórmula del Sharp se conserva en [ESP-IDF](proyectos/p5_adc/espidf/components/sharp_sensor/sharp_sensor.c#L48) y [Zephyr](proyectos/p5_adc/zephyr/src/main.c#L39).

<!-- Notas: Es una prueba matemática con valores del componente, no una medida física. La rutina real recibe mV enteros, por lo que se pueden probar 762 y 763 mV. Añadir 199, 200, 1325 y 1326 mV para verificar ambos extremos. El modelo de dos puntos también debe contrastarse con distancias reales. -->

---

## Bloque 4. Modos de consumo

**P6 · ¿Conviene continuar el programa o arrancar de nuevo?**

Durante la espera entre dos medidas, el nodo puede reducir su actividad. El coste de volver a trabajar depende del modo elegido.

| Modo | Al despertar | Señal que buscamos en la consola |
|---|---|---|
| Sueño ligero | La ejecución continúa y conserva las variables | El contador de reanudaciones aumenta |
| Sueño profundo | El programa vuelve a arrancar | Se repite el mensaje de inicio y aparece la causa de despertar |

**ESP-IDF** permite solicitar el sueño ligero directamente. **Zephyr** deja que su política de energía elija el estado cuando los hilos están bloqueados.

<!-- Notas: P6 programa el despertar a los cinco segundos. Ejecutar por separado las variantes ligera y profunda. La consola permite observar continuidad o reinicio. Para cuantificar el ahorro hace falta un instrumento de medida. -->

---

## El sueño ligero conserva el contador

**Bloque 4 · Consumo energético · P6**

La variante ligera permite observar las reanudaciones sin volver a iniciar el programa.

**ESP-IDF** · [P6 / main.c · L14–15](proyectos/p6_consumo/espidf/main/main.c#L14)

```c
ESP_ERROR_CHECK(esp_light_sleep_start());
printf("Reanudación %u, causa=%d\n", i, esp_sleep_get_wakeup_cause());
```

**Zephyr** · [P6 / main.c · L16–17](proyectos/p6_consumo/zephyr/src/main.c#L16)

```c
k_sleep(K_SECONDS(5));
printk("Reanudación %u, causa=%d\n", i, esp_sleep_get_wakeup_cause());
```

ESP-IDF solicita el sueño ligero de forma explícita. Zephyr bloquea el hilo y deja la decisión a la política de energía activada en [light.conf](proyectos/p6_consumo/zephyr/light.conf).

<!-- Notas: Compilar con LIGHT_SLEEP=ON en ESP-IDF y EXTRA_CONF_FILE=light.conf en Zephyr. Un contador creciente demuestra continuidad. Para identificar el modo físico hay que contrastar causa de despertar y consumo. -->

---

## El sueño profundo reinicia el programa

**Bloque 4 · Consumo energético · P6**

En ambos proyectos se espera un segundo después del arranque y se programa el despertar cinco segundos más tarde.

**ESP-IDF** · [P6 / main.c · L11, 19](proyectos/p6_consumo/espidf/main/main.c#L11)

```c
ESP_ERROR_CHECK(esp_sleep_enable_timer_wakeup(5000000ULL));
esp_deep_sleep_start();
```

**Zephyr** · [P6 / main.c · L10–13, 22](proyectos/p6_consumo/zephyr/src/main.c#L10)

```c
if (esp_sleep_enable_timer_wakeup(5000000ULL) != ESP_OK) {
    printk("Error configurando despertar\n");
    return 1;
}
sys_poweroff();
```

Los dos usan `esp_sleep_enable_timer_wakeup`. Zephyr ofrece `sys_poweroff()` para apagar el sistema, pero la configuración del despertar sigue dependiendo de Espressif.

<!-- Notas: Mostrar la causa del despertar en la consola. Se espera un nuevo mensaje de arranque con el indicador de temporizador. No hay un periodo total exacto de seis segundos porque también interviene el arranque. -->

---

## El consumo se compara por ciclo completo

**Bloque 4 · Consumo energético · P6**

**Ensayo propuesto.** Registrar 30 ciclos de P6 por modo. Incluir el arranque o la reanudación, el tiempo activo y los cinco segundos de reposo.

- **ESP-IDF.** Revisar los bloqueos de energía `esp_pm_lock` y detener periféricos que impidan el reposo.
- **Zephyr.** Distinguir la política del sistema de la suspensión de dispositivos. Usar gestión de energía por dispositivo cuando el controlador la admita.
- **Instrumentación.** Medir la corriente en el mismo punto de alimentación y separar las fases de actividad y reposo.

**Conclusión del bloque.** El sueño profundo obliga a reiniciar. Para saber si compensa, hay que sumar la carga de todas las fases y dividirla por la duración del ciclo. El resultado es la corriente media.

<!-- Notas: Mantener iguales tensión, radio, LED, consola y periodo. Registrar al menos 30 ciclos, incluidos arranque y reconexión si los hay. Con mA y segundos se obtienen mC. Un sueño más profundo puede gastar más por ciclo si la inicialización es larga. Comprobar también cuántas muestras llegan a tiempo. -->

---

## Bloque 5. Actualizaciones remotas y recuperación

**P7 · ¿Cómo evitamos perder el nodo si instalamos una versión defectuosa?**

Una actualización OTA transmite el firmware por radio. El cargador de arranque decide qué imagen ejecutar y la aplicación comprueba si puede prestar servicio.

1. **v1 funciona.** Se instala por USB junto con el cargador.
2. **v2 supera la prueba.** Se recibe por radio, arranca y confirma que la comunicación funciona.
3. **v3 falla a propósito.** Si la recuperación funciona, el siguiente arranque devuelve el nodo a v2.

En **ESP-IDF** el nodo descarga la imagen por HTTPS. En **Zephyr** un cliente Bluetooth LE se la envía por MCUmgr y MCUboot gestiona el arranque.

<!-- Notas: Distinguir transferencia, arranque y confirmación. La secuencia describe el ensayo previsto. Se han compilado las tres versiones de ambas plataformas. La reversión física sigue pendiente. -->

---

## ¿Quién inicia la actualización?

**Bloque 5 · Actualizaciones OTA · P7**

Ambas versiones reciben un firmware por radio y conservan la imagen anterior durante la prueba.

**ESP-IDF** · [P7 / main.c · L53, 64, 72](proyectos/p7_ota/espidf/main/main.c#L53)

```c
esp_err_t rc = esp_https_ota_begin(&cfg, &handle);
rc = esp_https_ota_perform(handle);
return esp_https_ota_finish(handle);
```

**Zephyr** · [P7 / prj.conf · L12, 20, 24](proyectos/p7_ota/zephyr/prj.conf#L12)

```ini
CONFIG_MCUMGR_GRP_IMG=y
CONFIG_MCUMGR_TRANSPORT_BT=y
CONFIG_BOOTLOADER_MCUBOOT=y
```

En ESP-IDF, al introducir `u`, el nodo descarga el binario por HTTPS. En Zephyr, un cliente BLE envía la imagen al servicio MCUmgr y solicita el arranque de prueba.

<!-- Notas: El código de ESP-IDF muestra inicio, transferencia y cierre. En Zephyr el servicio se configura en prj.conf y la aplicación anuncia ANIOT-OTA. El cliente elige Test y Reset. El transporte y el cargador tienen responsabilidades separadas. -->

---

## ¿Dónde se guarda la nueva imagen?

**Bloque 5 · Actualizaciones OTA · P7**

| Decisión | ESP-IDF | Zephyr con MCUboot |
|---|---|---|
| Distribución de flash | [Tabla CSV](proyectos/p7_ota/espidf/partitions.csv) con factory, ota_0, ota_1 y otadata | Particiones de Devicetree para el cargador y las áreas primaria y secundaria |
| Formato y versión | Binario de aplicación ESP con versión en `esp_app_desc_t` | Imagen con cabecera, versión y metadatos de validación que prepara `imgtool` |
| Transferencia | `esp_https_ota` descarga por HTTPS y escribe en el área de actualización | MCUmgr recibe la imagen por SMP sobre BLE y la escribe en el área secundaria |
| Arranque | El cargador selecciona la partición según otadata | [MCUboot](proyectos/p7_ota/zephyr/sysbuild.conf) intercambia las imágenes por movimiento |

**Antes de actualizar**, comprobar que la imagen firmada cabe en el espacio útil y que la estrategia admite reversión.

<!-- Notas: ESP-IDF conserva además una aplicación de fábrica. En Zephyr se puede integrar MCUboot mediante sysbuild. Reservar espacio para los metadatos y, según el modo de intercambio, el área auxiliar. MCUmgr gestiona la transferencia y MCUboot controla el arranque. Un diseño de sobrescritura sin copia recuperable no permite este ensayo de reversión. -->

---

## ¿Quién decide si se conserva la imagen?

**Bloque 5 · Actualizaciones OTA · P7**

La v2 confirma el arranque si funciona la comunicación. La v3 simula un fallo antes de confirmar. El resultado esperado tras reiniciar es volver a la v2.

**ESP-IDF** · [P7 / main.c · L88–93](proyectos/p7_ota/espidf/main/main.c#L88)

```c
if (rc) {
    printf("Autodiagnóstico fallido, solicitando reversión\n");
    ESP_ERROR_CHECK(esp_ota_mark_app_invalid_rollback_and_reboot());
    return;
}
ESP_ERROR_CHECK(esp_ota_mark_app_valid_cancel_rollback());
```

**Zephyr** · [P7 / main.c · L37–43](proyectos/p7_ota/zephyr/src/main.c#L37)

```c
if (trial && IS_ENABLED(CONFIG_ANIOT_FAIL_TRIAL)) rc = -EIO;
if (rc) {
    printk("Fallo de autodiagnóstico=%d, prueba=%d\n", rc, trial);
    k_sleep(K_SECONDS(2));
    if (trial) sys_reboot(SYS_REBOOT_COLD);
    return 1;
}
```

ESP-IDF marca la imagen como inválida antes del reinicio. En Zephyr, MCUboot revierte el intercambio si la imagen de prueba se reinicia sin llamar a [`boot_write_img_confirmed()`](proyectos/p7_ota/zephyr/src/main.c#L44).

<!-- Notas: Son ramas alternativas. Mostrar el bloque completo del enlace. En ESP-IDF la línea 86 está protegida por CONFIG_ANIOT_FAIL_TRIAL. En Zephyr hay que seleccionar Test y Reset, sin confirmar desde el cliente. La prueba física sigue pendiente. -->

---

## ¿Qué protege cada laboratorio?

**Bloque 5 · Actualizaciones OTA · P7**

| Control | ESP-IDF | Zephyr |
|---|---|---|
| Conexión | HTTPS valida el certificado del servidor | El servicio BLE de laboratorio admite conexiones sin emparejamiento |
| Imagen | La aplicación comprueba el proyecto y rechaza la misma versión | MCUboot verifica la firma ECDSA P-256 |
| Recuperación | El cargador permite descartar una imagen pendiente | El intercambio de prueba permite restaurar la imagen anterior |

**Conclusión del bloque.** HTTPS permite comprobar con qué servidor se conecta el nodo. La firma permite comprobar quién autorizó la imagen. Son controles complementarios.

**Evidencia.** Se verificaron las firmas de las tres imágenes Zephyr con `imgtool verify`. Queda por comprobar la recuperación en placa siguiendo la [guía de P7](proyectos/p7_ota/README.md).

<!-- Notas: La conexión HTTPS y la firma de firmware protegen aspectos distintos. Ningún laboratorio configura una política anti-rollback por contador de seguridad ni el cifrado completo de flash. El ejemplo de ESP-IDF no habilita Secure Boot. Las credenciales de laboratorio se incluyen en el binario de ESP-IDF. -->

---

## Cómo comparar las dos implementaciones

Misma placa, sensores, alimentación, frecuencia de CPU, carga, nivel de registro y optimización equivalente. Anotar versiones, configuración y número de núcleos activos.

| Métrica | Procedimiento propuesto | Resultado que se presentará |
|---|---|---|
| Flash y RAM | `idf.py size` y objetivos `rom_report` / `ram_report` de Zephyr | Bytes por sección y margen de pila por separado |
| Compilación | Cinco construcciones limpias y cinco incrementales en el mismo equipo | Mediana en segundos por modalidad |
| Temporización | Marcar con GPIO el disparo y la entrega de 1000 muestras | Latencia mediana, percentil 95, máximo y pérdidas |
| Consumo | Integrar la corriente en 30 ciclos comparables | mC por ciclo y mA de media |
| OTA | Probar v2 válida y v3 fallida. En Zephyr, añadir una firma incorrecta | Versión final y tiempo de recuperación |

**Pendiente de medir.** La compilación de los proyectos permite estudiar el código. Las cifras de los ejemplos temporales son ilustrativas.

<!-- Notas: Alinear el alcance del informe de memoria, separando aplicación y cargador. Medir aparte el máximo dinámico del heap. En compilación incremental modificar el mismo tipo de archivo y excluir descargas. Para evaluar portabilidad, repetir el cambio de placa y contar qué archivos de aplicación, configuración y controladores cambia cada equipo. -->

---

## ¿Cuándo compensa migrar a Zephyr?

**Mantener ESP-IDF** si el producto seguirá en ESP32 y depende de la calibración, los modos de sueño o el arranque seguro específicos de Espressif. Las prácticas ya encapsulan parte de esa complejidad.

**Elegir Zephyr** si el proyecto necesita varias familias de placas y los controladores cubren sus requisitos. El trabajo inicial consiste en describir el hardware y comprobar qué funciones ofrece cada puerto.

**Lo que muestran las prácticas.** P3 conserva el formato de la muestra y P5 conserva la curva de distancia. P6 todavía usa una función de Espressif para despertar. La portabilidad depende de la capa que se quiera sustituir.

<!-- Notas: El criterio para decidir es cuánto código se puede conservar sin perder comportamiento. En P3 se conserva el mensaje, en P4 la transacción y en P5 la curva. Los puntos con mayor incertidumbre son la calibración, el despertar y la recuperación tras actualizar. No hay evidencia experimental para declarar un ganador en memoria, consumo o latencia. -->

---

## Anexo · Acceso directo a los 14 proyectos

| Práctica | Espressif | Zephyr |
|---|---|---|
| P1 · GPIO | [ESP-IDF](proyectos/p1_gpio/espidf/main/main.c) | [Zephyr](proyectos/p1_gpio/zephyr/src/main.c) |
| P2 · Temporizador | [ESP-IDF](proyectos/p2_timer/espidf/main/main.c) | [Zephyr](proyectos/p2_timer/zephyr/src/main.c) |
| P3 · Cola del SHTC3 | [ESP-IDF](proyectos/p3_cola/espidf/main/main.c) | [Zephyr](proyectos/p3_cola/zephyr/src/main.c) |
| P4 · I²C | [ESP-IDF](proyectos/p4_i2c/espidf/main/sht.c) | [Zephyr](proyectos/p4_i2c/zephyr/src/main.c) |
| P5 · ADC Sharp | [ESP-IDF](proyectos/p5_adc/espidf/components/sharp_sensor/sharp_sensor.c) | [Zephyr](proyectos/p5_adc/zephyr/src/main.c) |
| P6 · Consumo | [ESP-IDF](proyectos/p6_consumo/espidf/main/main.c) | [Zephyr](proyectos/p6_consumo/zephyr/src/main.c) |
| P7 · OTA | [ESP-IDF](proyectos/p7_ota/espidf/main/main.c) | [Zephyr](proyectos/p7_ota/zephyr/src/main.c) |

[Guía de montaje y compilación](proyectos/README.md) · [Prueba de actualización y recuperación](proyectos/p7_ota/README.md)

<!-- Notas: Los enlaces son relativos al Markdown. Conservar la carpeta proyectos junto al archivo. Los antecedentes del repositorio están en Practica 3, practica 4 y practica 5. -->

---

## Anexo · Documentación técnica por bloque

1. **Entorno y GPIO.** [ESP-IDF y JTAG](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/jtag-debugging/index.html) · [ESP32-DevKitC en Zephyr](https://docs.zephyrproject.org/latest/boards/espressif/esp32_devkitc/doc/index.html) · [Devicetree y Kconfig](https://docs.zephyrproject.org/latest/build/dts/dt-vs-kconfig.html).
2. **Concurrencia.** [FreeRTOS en ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/freertos_idf.html) · [ESP Timer](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/esp_timer.html) · [Temporizadores de Zephyr](https://docs.zephyrproject.org/latest/kernel/services/timing/timers.html) · [Colas de mensajes](https://docs.zephyrproject.org/latest/kernel/services/data_passing/message_queues.html).
3. **Adquisición.** [Calibración ESP32](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/adc_calibration.html) · [I²C en Zephyr](https://docs.zephyrproject.org/latest/hardware/peripherals/i2c.html) · [Sensores](https://docs.zephyrproject.org/latest/hardware/peripherals/sensor/fetch_and_get.html) · [ADC](https://docs.zephyrproject.org/latest/hardware/peripherals/adc.html).
4. **Consumo.** [Reposo en ESP32](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/sleep_modes.html) · [Política del sistema](https://docs.zephyrproject.org/latest/services/pm/system.html) · [Gestión de dispositivos](https://docs.zephyrproject.org/latest/services/pm/device.html).
5. **Actualización.** [OTA y reversión en ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/ota.html) · [Gestión remota en Zephyr](https://docs.zephyrproject.org/latest/services/device_mgmt/index.html) · [Diseño de MCUboot](https://docs.mcuboot.com/design.html).
