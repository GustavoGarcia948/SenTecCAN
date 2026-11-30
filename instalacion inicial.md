# SenTecCAN — Instalación inicial

Documentación de referencia del estado inicial del proyecto **SenTecCAN**, un firmware para
**Raspberry Pi Pico (RP2040)** basado en el **Pico SDK** y **FreeRTOS**.

> Autor: Enrique García
> Fecha de esta documentación: noviembre de 2025

---

## 1. Descripción del proyecto

En su estado inicial, el firmware configura el LED integrado de la Pico para que **parpadee a
0.5 Hz** (1 segundo encendido, 1 segundo apagado) usando una tarea de FreeRTOS creada con
**memoria estática**. También inicializa la salida estándar por **USB CDC** (`stdio_usb`),
lo que permite ver mensajes por un puerto serie virtual.

Este proyecto sirve como base ("hola mundo" con RTOS) para el desarrollo posterior de un
sensor de temperatura con comunicación CAN (de ahí el nombre SenTecCAN).

## 2. Hardware objetivo

| Elemento | Valor |
|---|---|
| Placa | Raspberry Pi Pico (original) |
| Microcontrolador | RP2040 (doble núcleo Cortex-M0+) |
| `PICO_BOARD` | `pico` (el CMake aborta si se usa otra placa) |
| LED | `PICO_DEFAULT_LED_PIN` (GPIO 25, LED integrado) |
| Núcleos usados por FreeRTOS | Solo el **core 0** (`configNUMBER_OF_CORES = 1`) |

## 3. Herramientas y versiones

El proyecto fue creado con la extensión **Raspberry Pi Pico** de VS Code, que instala las
herramientas en `%USERPROFILE%\.pico-sdk` (Windows) o `~/.pico-sdk` (Linux/macOS):

| Herramienta | Versión | Ruta (Windows) |
|---|---|---|
| Pico SDK | 2.3.1 | `%USERPROFILE%\.pico-sdk\sdk\2.3.1` |
| Toolchain ARM GCC | 15_2_Rel1 | `%USERPROFILE%\.pico-sdk\toolchain\15_2_Rel1` |
| CMake | 4.3.4 | `%USERPROFILE%\.pico-sdk\cmake\v4.3.4` |
| Ninja | 1.13.2 | `%USERPROFILE%\.pico-sdk\ninja\v1.13.2` |
| picotool | 2.3.1 | `%USERPROFILE%\.pico-sdk\picotool\2.3.1` |
| OpenOCD | 0.12.0+dev | `%USERPROFILE%\.pico-sdk\openocd\0.12.0+dev` |
| FreeRTOS-Kernel | V11.2.0 | Descargado automáticamente por CMake (FetchContent) |

Extensiones de VS Code recomendadas: **Raspberry Pi Pico**, **CMake Tools** y **C/C++**
(ver `.vscode/extensions.json`).

## 4. Estructura del proyecto

```
SenTecCAN/
├── main.c                  # Código principal: tarea de parpadeo del LED con FreeRTOS
├── FreeRTOSConfig.h        # Configuración del kernel FreeRTOS
├── CMakeLists.txt          # Definición del proyecto, SDK y FreeRTOS
├── pico_sdk_import.cmake   # Importación estándar del Pico SDK
├── .vscode/                # Configuración de VS Code (tareas, depuración, kits CMake)
├── build/                  # Directorio de compilación (generado, no versionar)
└── .gitignore
```

## 5. Configuración de CMake (`CMakeLists.txt`)

Puntos clave:

- Proyecto: `SenTecCAN`, lenguajes C (C11), C++ (C++17) y ASM.
- `PICO_BOARD = pico`; hay una verificación que **falla la configuración** si la placa no es
  la Pico original.
- **FreeRTOS V11.2.0** se descarga con `FetchContent` desde el repositorio oficial y se usa el
  port para RP2040 (`portable/ThirdParty/GCC/RP2040`). La configuración se toma del directorio
  del proyecto (`FREERTOS_CONFIG_FILE_DIRECTORY`).
- Librerías enlazadas: `pico_stdlib` y `FreeRTOS-Kernel-Static` (solo asignación estática).
- stdio: **USB habilitado**, UART deshabilitado.
- Definiciones de compilación relevantes:
  - `PICO_ENABLE_USB_RESET_VIA_VENDOR_INTERFACE=1` y `PICO_ENABLE_USB_RESET_VIA_BAUD_RATE=1`:
    permiten que picotool reinicie la placa a modo BOOTSEL sin pulsar el botón.
  - `PICO_STDIO_USB_CONNECT_WAIT_TIMEOUT_MS=0`: no espera a que se conecte un terminal USB.
- `pico_add_extra_outputs` genera los artefactos `.uf2`, `.hex`, `.bin`, `.map`, etc.

## 6. Configuración de FreeRTOS (`FreeRTOSConfig.h`)

| Parámetro | Valor | Nota |
|---|---|---|
| `configUSE_PREEMPTION` | 1 | Planificador apropiativo con time slicing |
| `configTICK_RATE_HZ` | 1000 | Tick de 1 ms |
| `configMAX_PRIORITIES` | 4 | |
| `configMINIMAL_STACK_SIZE` | 256 | En palabras |
| `configSUPPORT_DYNAMIC_ALLOCATION` | 0 | **Solo memoria estática**, sin heap del RTOS |
| `configUSE_TIMERS` | 1 | Requerido por la interoperabilidad con el Pico SDK |
| `configCHECK_FOR_STACK_OVERFLOW` | 2 | Con hook `vApplicationStackOverflowHook` en `main.c` |
| `configNUMBER_OF_CORES` | 1 | El scheduler corre solo en el core 0 |
| `configSUPPORT_PICO_SYNC_INTEROP` | 1 | Integración con primitivas de sincronización del SDK |
| `configSUPPORT_PICO_TIME_INTEROP` | 1 | Integración con las funciones de tiempo del SDK |
| `configASSERT` | `panic(...)` | Las aserciones del kernel llaman a `panic` del SDK |

## 7. Funcionamiento de `main.c`

1. `main()` inicializa el GPIO del LED (`PICO_DEFAULT_LED_PIN`) como salida y lo apaga.
2. Crea la tarea `blink_led_task` con `xTaskCreateStatic` (stack de 256 palabras, prioridad
   `tskIDLE_PRIORITY + 1`).
3. Arranca el scheduler con `vTaskStartScheduler()`; si retorna, se llama a `panic`.
4. La tarea:
   - Inicializa `stdio_usb` **ya con el scheduler corriendo** (el SDK atiende USB por IRQ).
   - Conmuta el LED cada 1000 ms (`LED_HALF_PERIOD_MS`) con `vTaskDelayUntil` para un
     periodo exacto de 2 s (0.5 Hz).
5. `vApplicationStackOverflowHook` llama a `panic` indicando la tarea que desbordó su stack.

## 8. Compilar el proyecto

### Desde VS Code (recomendado)

1. Abrir la carpeta del proyecto en VS Code con la extensión Raspberry Pi Pico instalada.
2. Ejecutar la tarea **"Compile Project"** (Terminal → Run Build Task, o `Ctrl+Shift+B`).
   Internamente ejecuta `ninja -C build`.

> La primera configuración de CMake descarga FreeRTOS-Kernel desde GitHub, por lo que se
> necesita conexión a internet.

### Desde la terminal

```powershell
# Configurar (solo la primera vez o tras cambiar CMakeLists.txt)
cmake -S . -B build -G Ninja

# Compilar
ninja -C build
```

El binario resultante es `build\SenTecCAN.uf2` (y `.elf` para depuración).

## 9. Cargar el firmware en la Pico

### Opción A — picotool (tarea "Run Project")

Con el firmware anterior ya corriendo (gracias a las definiciones de USB reset no hace falta
el botón BOOTSEL):

```powershell
picotool load build\SenTecCAN.uf2 -fx
```

### Opción B — Arrastrar y soltar (BOOTSEL)

1. Mantener presionado el botón **BOOTSEL** mientras se conecta el USB.
2. La Pico aparece como unidad `RPI-RP2`.
3. Copiar `build\SenTecCAN.uf2` a esa unidad; la placa se reinicia sola.

### Opción C — Depurador (tarea "Flash" con OpenOCD)

Requiere un debug probe (CMSIS-DAP, p. ej. Raspberry Pi Debug Probe) conectado a los pines
SWD. La tarea "Flash" de VS Code usa OpenOCD para programar y reiniciar. La depuración paso
a paso está configurada en `.vscode/launch.json`.

## 10. Verificación

- El LED integrado debe parpadear: 1 s encendido, 1 s apagado.
- La placa expone un puerto **serie USB (CDC)**; puede abrirse con un monitor serie
  (cualquier baudrate) para futuras salidas de `printf`.

## 11. Notas para el desarrollo futuro

- Toda creación de objetos de FreeRTOS debe ser **estática** (`xTaskCreateStatic`,
  `xQueueCreateStatic`, …) mientras `configSUPPORT_DYNAMIC_ALLOCATION` sea 0.
- Si se agregan tareas con mayor consumo de stack, recordar que
  `configCHECK_FOR_STACK_OVERFLOW = 2` detectará desbordes y llamará a `panic`.
- Para usar mutexes, semáforos o colas habrá que habilitar las opciones correspondientes en
  `FreeRTOSConfig.h` (actualmente deshabilitadas).
- El plan del proyecto es incorporar lectura de un **sensor de temperatura** y comunicación
  **CAN** sobre esta base.
