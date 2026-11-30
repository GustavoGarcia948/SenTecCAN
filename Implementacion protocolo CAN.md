# Implementación protocolo CAN

Documentación de la integración del protocolo CAN FD en el proyecto **SenTecCAN**
(Raspberry Pi Pico + FreeRTOS), con el objetivo inicial de establecer un
programa de *loopback* entre el Pico y la PC.

Fecha: 12 de noviembre de 2026
Autor: Enrique Garcia

---

## 1. Hardware utilizado

### 1.1 Raspberry Pi Pico (RP2040)

Microcontrolador anfitrión. Ejecuta FreeRTOS (kernel V11.2.0, puerto RP2040) y
se comunica con el controlador CAN por SPI.

### 1.2 Microchip MCP251863 (controlador CAN FD externo)

El **MCP251863** integra en un solo encapsulado dos chips de Microchip:

- **MCP2518FD**: controlador CAN FD externo con interfaz SPI.
- **ATA6563**: transceptor CAN FD de alta velocidad (hasta 8 Mbit/s).

Por esta razón **no requiere una librería propia**: es 100 % compatible con el
API oficial de Microchip para la familia MCP251xFD (`drv_canfdspi`).

En este proyecto el MCP251863 está montado en la placa **Canis Labs CANPico
rev 2**, que se conecta directamente sobre el Raspberry Pi Pico. El pinout de
la rev 2 es idéntico al de la rev 1 (la rev 2 solo agrega puentes de soldadura
cortables para liberar 3 GPIOs).

Características relevantes:

| Parámetro | Valor |
|---|---|
| Interfaz con el MCU | SPI (modo 0, hasta 17 MHz con cristal de 40 MHz) |
| Cristal de la placa | 40 MHz |
| RAM de mensajes | 2 KB (FIFOs configurables) |
| CAN FD | ISO 11898-1:2015, payload hasta 64 bytes |

### 1.3 WeAct Studio USB2CANFDV1 (adaptador PC)

Adaptador **USB a CAN FD** usado en el lado de la PC. Permite enviar y recibir
tramas CAN/CAN FD desde Windows con su herramienta oficial, o desde
`python-can` (si se usa firmware candlelight/gs_usb).

Repositorio oficial: <https://github.com/WeActStudio/WeActStudio.USB2CANFDV1>

---

## 2. Conexiones (Pico ↔ MCP251863 en la CANPico)

La placa **CANPico** cablea el MCP251863 al periférico **SPI1** del RP2040 con
pines fijos (fuente: SDK oficial `canis-can-sdk`,
`mcp25xxfd/rp2/mcp25xxfd-rp2.h`):

| Señal MCP251863 | Pin del Pico | Función RP2040 |
|---|---|---|
| XSTBY (standby transceptor) | **GP3** | GPIO salida — **en bajo** para habilitar CANH/CANL |
| nINT       | **GP5**  | GPIO entrada con pull-up (activo en bajo) |
| nCS        | **GP6**  | GPIO (CS por software) |
| SDO (MISO) | **GP8**  | SPI1 RX |
| SCK        | **GP10** | SPI1 SCK |
| SDI (MOSI) | **GP11** | SPI1 TX |

Otros pines de la CANPico (no usados por este firmware): GP4 = CLK0/SOF del
controlador, GP21/GP22 = RX/TX directos del transceptor (para CANHack /
análisis de bus).

> El reloj SPI se configura a **17 MHz**, el máximo permitido por el MCP2518FD
> (`FSCK ≤ 0.85 × (FSYSCLK / 2)` con `FSYSCLK = 40 MHz`), ajustable en
> `CANFD_SPI_BAUDRATE` (`canfd/common.h`).

---

## 3. Librería utilizada

No existe una extensión de VS Code ni una librería del Pico SDK para este
chipset, por lo que se integró el **API oficial de Microchip MCP251xFD
(canfdspi)**, tomando como referencia el port para Raspberry Pi Pico:

- Port de referencia: <https://github.com/Pier836/MCP2518FD-on-Raspberry-Pico>
- API original de Microchip: *MCP251xFDcanfdspiAPIforSAMV71_v1_1*

### Archivos agregados en `canfd/`

| Archivo | Origen | Descripción |
|---|---|---|
| `drv_canfdspi_api.c/.h` | Microchip (sin modificar) | API principal del controlador CAN FD |
| `drv_canfdspi_defines.h` | Microchip (sin modificar) | Enumeraciones y definiciones (bitrates, FIFOs, DLC, etc.) |
| `drv_canfdspi_register.h` | Microchip (sin modificar) | Mapa de registros del MCP2518FD |
| `common.h` | Propio | Configuración de placa: pines, dispositivo SPI, baudrate |
| `drv_spi.c/.h` | Propio (adaptado del port) | Implementación SPI para RP2040: init, transferencia con CS por GPIO, lectura del pin nINT |
| `can_loopback.c/.h` | Propio | Aplicación de loopback (inicialización del chip y atención de mensajes) |

---

## 4. Configuración del bus CAN FD

Definida en `canfd/can_loopback.c` (`CANFD_Loopback_Init`):

| Parámetro | Valor |
|---|---|
| Bitrate nominal (arbitraje) | **500 kbit/s** |
| Bitrate de datos (BRS) | **2 Mbit/s** (`CAN_500K_2M`) |
| Reloj del controlador | `CAN_SYSCLK_40M` |
| SSP | `CAN_SSP_MODE_AUTO` |
| ISO CRC | Habilitado |
| FIFO TX (`CAN_FIFO_CH1`) | 7 mensajes × 64 bytes |
| FIFO RX (`CAN_FIFO_CH2`) | 15 mensajes × 64 bytes |
| Filtro RX | Filtro 0 con máscara en cero → **acepta cualquier ID** |
| Pin nINT | Configurado como interrupción de recepción (`GPIO_MODE_INT`) |
| Modo de operación | `CAN_NORMAL_MODE` (CAN FD) |

Secuencia de inicialización (API de Microchip):

1. `DRV_CANFDSPI_Reset`
2. `DRV_CANFDSPI_EccEnable` + `DRV_CANFDSPI_RamInit`
3. `DRV_CANFDSPI_Configure` (ISO CRC, sin TEF)
4. Configuración de FIFOs TX/RX
5. Filtro y máscara → enlace al FIFO RX
6. `DRV_CANFDSPI_BitTimeConfigure(CAN_500K_2M, CAN_SSP_MODE_AUTO, CAN_SYSCLK_40M)`
7. Habilitación de eventos de recepción
8. `DRV_CANFDSPI_OperationModeSelect(CAN_NORMAL_MODE)` y verificación del modo

> **Importante:** la velocidad del WeAct USB2CANFDV1 en la PC debe coincidir
> (500k nominal / 2M datos). Para cambiarla, modificar `CAN_500K_2M` en
> `CANFD_Loopback_Init`.

---

## 5. Programa de loopback

### Comportamiento

Todo mensaje CAN/CAN FD que reciba el Pico se responde con **CAN ID 0x000**,
trama **CAN clásica** de **8 bytes**:

| Bytes | Contenido |
|---|---|
| 0–3 | **Info de la PC**: eco de los primeros 4 bytes recibidos (rellenados con `0x00` si el mensaje fue más corto) |
| 4–7 | **Respuesta del Pico**: contador de mensajes recibidos, `uint32` little-endian |

Ejemplo: la PC envía ID `0x123` con datos `11 22 33 44` → el Pico responde
ID `0x000` con `11 22 33 44 01 00 00 00` (primer mensaje recibido).

> La recepción acepta tramas clásicas y CAN FD (hasta 64 bytes, 2 Mbit/s).
> La respuesta usa CAN clásico porque la transmisión FD+BRS a 2M presenta
> errores de fase de datos en la CANPico 2 (ajuste de SSP pendiente); ver
> `Documentacion modulo CANFD.md`.

### Estructura en FreeRTOS (`main.c`)

- **Tarea `LED`** (prioridad idle+1): parpadeo a 0.5 Hz, indicador de vida.
- **Tarea `CAN`** (prioridad idle+2, stack 1024 palabras):
  1. Inicializa USB-CDC (`stdio_usb_init`).
  2. Inicializa el MCP251863 (`CANFD_Loopback_Init`); reintenta cada 500 ms si falla.
  3. Bucle: cada 1 ms drena el FIFO de recepción (`CANFD_Loopback_Poll`) y
     responde cada mensaje.
- Cada trama recibida se imprime por el puerto serie USB para depuración.

---

## 6. Cambios en archivos existentes

### `CMakeLists.txt`

- Nuevas fuentes del ejecutable: `canfd/drv_spi.c`, `canfd/drv_canfdspi_api.c`,
  `canfd/can_loopback.c`.
- Nueva librería enlazada: `hardware_spi`.
- Nuevo directorio de includes: `${CMAKE_CURRENT_LIST_DIR}/canfd`.

### `FreeRTOSConfig.h`

- Se agregó `#define INCLUDE_vTaskDelay 1` (requerido por la tarea CAN).

### `main.c`

- Nueva tarea estática `can_loopback_task` con la lógica de loopback.
- `stdio_usb_init()` se movió de la tarea LED a la tarea CAN (sigue
  ejecutándose con el scheduler activo).

---

## 7. Procedimiento de prueba

1. Compilar y flashear `build/SenTecCAN.uf2` al Pico (BOOTSEL o "Run Project").
2. Conectar el bus: `CANH`/`CANL` del MCP251863 ↔ `CANH`/`CANL` del WeAct
   USB2CANFDV1 (con terminación de 120 Ω en ambos extremos).
3. Configurar el adaptador en la PC: **CAN FD, 500 kbit/s nominal, 2 Mbit/s
   datos**.
4. Enviar cualquier trama desde la PC y verificar la respuesta con ID `0x000`
   (eco de 4 bytes + contador).
5. Opcional: abrir el puerto serie USB del Pico para ver el log de tramas
   recibidas.

---

## 8. Referencias

- Hoja de datos MCP251863: <https://www.microchip.com/en-us/product/MCP251863>
- Canis Labs CANPico (hardware y firmware): <https://github.com/kentindell/canhack/tree/master/CANPico>
- Canis Labs CAN SDK para C (pinout de la CANPico): <https://github.com/kentindell/canis-can-sdk>
- API MCP251xFD de Microchip: <https://ww1.microchip.com/downloads/aemDocuments/documents/APID/ProductDocuments/SoftwareLibraries/Firmware/MCP251xFDcanfdspiAPIforSAMV71_v1_1.zip>
- Port para Raspberry Pi Pico: <https://github.com/Pier836/MCP2518FD-on-Raspberry-Pico>
- WeAct Studio USB2CANFDV1: <https://github.com/WeActStudio/WeActStudio.USB2CANFDV1>
