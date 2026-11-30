# Documentación del módulo CAN FD (`canfd/`)

Explicación del código del módulo CAN del proyecto **SenTecCAN**: Raspberry Pi
Pico + placa **CANPico 2** (controlador **MCP251863** = MCP2518FD + transceptor
ATA6563) comunicándose con la PC vía WeAct USB2CANFDV1.

Estado: **loopback funcional** (verificado el 29/11/2026 con Cangaroo).

---

## 1. Arquitectura del módulo

```
main.c                      Tareas FreeRTOS (LED + CAN)
└── canfd/
    ├── can_loopback.c/.h   Aplicación: init del chip, loopback y diagnóstico
    ├── drv_spi.c/.h        Capa SPI del RP2040 (puerto específico de placa)
    ├── common.h            Configuración de placa: pines, SPI, constantes
    ├── drv_canfdspi_api.c/.h       ┐
    ├── drv_canfdspi_defines.h      ├ API oficial Microchip MCP251xFD
    └── drv_canfdspi_register.h     ┘ (sin modificar)
```

Capas, de abajo hacia arriba:

1. **`drv_spi`** — único punto de contacto con el hardware SPI del Pico.
2. **API Microchip (`drv_canfdspi_*`)** — maneja los registros del MCP2518FD a
   través de `DRV_SPI_TransferData()`; es genérico para toda la familia
   MCP251xFD/MCP251863.
3. **`can_loopback`** — lógica de la aplicación: configura el chip, recibe y
   responde tramas, y autodiagnóstica el enlace.

---

## 2. `common.h` — configuración de placa

Pinout fijo de la CANPico 2 (verificado contra el PCB oficial de Canis Labs):

| Constante | GPIO | Función |
|---|---|---|
| `CANFD_XSTBY_PIN` | 3 | STBY del transceptor (bajo = habilitado) |
| `CANFD_CLKO_PIN` | 4 | CLKO/SOF del MCP (tras reset = SYSCLK/10) |
| `CANFD_INT_PIN` | 5 | nINT (activo en bajo) |
| `CANFD_CS_PIN` | 6 | Chip select (manejado por GPIO) |
| `CANFD_MISO_PIN` | 8 | SPI1 RX ← SDO del chip |
| `CANFD_SCK_PIN` | 10 | SPI1 SCK |
| `CANFD_MOSI_PIN` | 11 | SPI1 TX → SDI del chip |
| `CANFD_TXD_PROBE_PIN` | 22 | Línea física TXD del transceptor (sonda) |
| `CANFD_RXD_PROBE_PIN` | 21 | Línea física RXD del transceptor (sonda) |

- `CANFD_SPI_DEVICE spi1` — la CANPico usa SPI1 (deja SPI0 libre).
- `CANFD_SPI_BAUDRATE 17 MHz` — máximo del MCP2518FD:
  `FSCK ≤ 0.85 × (FSYSCLK/2)` con cristal de 40 MHz. El RP2040 lo redondea a
  15.625 MHz reales.

---

## 3. `drv_spi.c` — capa SPI

| Función | Descripción |
|---|---|
| `DRV_SPI_Initialize()` | Configura SPI1 (modo 0, MSB first), CS como GPIO en alto, pull-up en MISO (diagnóstico: chip ausente se lee 0xFF), nINT como entrada con pull-up, y **XSTBY (GP3) en bajo** para habilitar el transceptor |
| `DRV_SPI_TransferData(idx, tx, rx, n)` | Transferencia full-duplex con CS bajo durante la transacción. Es la única función que el API de Microchip invoca |
| `DRV_SPI_SetBaudrate(baud)` | Cambia la velocidad del SPI en caliente (usada por el fallback de velocidades del init); devuelve la velocidad real |
| `DRV_CANFD_IntPinActive()` | Lee el pin nINT (true = activo). Disponible para migrar de polling a interrupciones |

---

## 4. `can_loopback.c` — aplicación

### 4.1 `CANFD_Loopback_Init()` — secuencia completa

```
1. DRV_SPI_Initialize()
2. Prueba de presencia con fallback de velocidad SPI (17→8→4→2→1 MHz):
   Reset → EccEnable → RamInit → escribe/lee patrón A5 5A C3 3C en la RAM
   del chip. Si ninguna velocidad responde, aborta (imprime lo leído:
   FF FF = chip sin alimentación/MISO suelto, 00 00 = línea en corto).
3. Medición del reloj real: measure_clko_hz() cuenta flancos en CLKO (GP4)
   con PIO durante 10 ms. CLKO = SYSCLK/10 tras el reset → selecciona la
   tabla de bit timing (40/20/10 MHz) automáticamente.
4. Configuración del controlador (CAN_CONFIG): ISO CRC on, sin TEF.
5. FIFOs:  TX = CAN_FIFO_CH1, 7 mensajes × 64 bytes
           RX = CAN_FIFO_CH2, 15 mensajes × 64 bytes
   (RAM usada: 7×72 + 15×72 = 1584 de 2048 bytes)
6. Filtro 0 + máscara en cero → acepta CUALQUIER ID → enlazado al FIFO RX.
7. Bit timing: CAN_500K_2M (500 kbit/s nominal, 2 Mbit/s datos, SSP auto).
8. GPIO0/GPIO1 del MCP como entradas GPIO (igual que el SDK de Canis).
9. Modo NORMAL con espera (set_mode_wait): la transición requiere que el
   controlador vea el bus en reposo; se espera hasta 200 ms.
10. Sonda TXD/RXD: transmite una trama (ID 0x555) y cuenta flancos
    eléctricos reales en GP22/GP21 con PIO → verifica el camino físico
    de transmisión en cada arranque.
```

Si cualquier paso crítico falla devuelve `false`; la tarea de `main.c`
reintenta cada 500 ms.

### 4.2 `CANFD_Loopback_Poll()` — bucle de recepción

Llamada cada 1 ms desde la tarea CAN:

1. Lee el evento del FIFO RX (`CAN_RX_FIFO_NOT_EMPTY_EVENT`) por SPI.
2. Mientras haya mensajes: `ReceiveMessageGet` → incrementa `rx_count` →
   imprime la trama por USB → `send_response()`.

### 4.3 `send_response()` — formato de la respuesta

Por cada trama recibida se transmite **una trama CAN clásica**:

| Campo | Valor |
|---|---|
| ID | `0x000` (`LOOPBACK_RESPONSE_ID`) |
| DLC | 8 |
| Bytes 0–3 | Eco de los primeros 4 bytes recibidos (rellenos con 0x00 si el mensaje fue más corto) |
| Bytes 4–7 | Contador de mensajes recibidos (`rx_count`), uint32 little-endian |

Antes de cargar la trama espera a que el FIFO TX tenga espacio
(`CAN_TX_FIFO_NOT_FULL_EVENT`).

> **Nota:** la respuesta es CAN clásico (FDF=0, BRS=0). La transmisión FD+BRS
> a 2M presenta errores de bit en fase de datos en esta placa (pendiente de
> ajuste del Secondary Sample Point); la recepción FD a 2M funciona bien.

### 4.4 Diagnóstico integrado

| Función | Qué hace |
|---|---|
| `CANFD_Loopback_StatusPrint()` | Heartbeat (cada 5 s desde `main.c`): modo de operación, TEC/REC, flags de error, SYSCLK medido, tabla de bit timing, resultado de la sonda TXD/RXD y total recibido. Si hubo errores, imprime el desglose por fase del registro CiBDIAG1: `N[...]` = fase nominal 500k, `D[...]` = fase de datos 2M (bit0 = envió dominante y leyó recesivo, ack = nadie confirmó, etc.) y lo limpia |
| `CANFD_Loopback_ScanBitrates()` | Herramienta de diagnóstico (no se llama automáticamente): prueba 125k/250k/500k/1M en modo escucha pasiva ~2.5 s cada una y reporta en cuál se decodifican tramas válidas. Útil si se sospecha que la PC transmite a otra velocidad. Interrumpe la operación normal ~10 s |
| `measure_pin_edges(pin, ms)` | "Osciloscopio por software": programa PIO de 3 instrucciones que cuenta flancos de subida en cualquier GPIO (`wait 0 pin; wait 1 pin; jmp x--`). Se usa para medir CLKO (reloj del chip) y para la sonda TXD/RXD |

### 4.5 Funciones auxiliares internas

- `set_mode_wait(modo)` — solicita un modo de operación y espera hasta 200 ms
  a que el chip lo confirme (los cambios de modo requieren bus en reposo).
- `DRV_CANFDSPI_TransmitAbortAll()` tras las pruebas de transmisión: una trama
  pendiente sin ACK bloquearía los siguientes cambios de modo.

---

## 5. `main.c` — integración con FreeRTOS

Dos tareas estáticas:

| Tarea | Prioridad | Stack | Función |
|---|---|---|---|
| `LED` | idle+1 | 256 | Parpadeo a 0.5 Hz (indicador de vida) |
| `CAN` | idle+2 | 1024 | `stdio_usb_init()` → `CANFD_Loopback_Init()` (con reintento) → bucle: detectar reconexión del terminal, heartbeat cada 5 s, `CANFD_Loopback_Poll()` cada 1 ms |

Notas:
- `stdio_usb_init()` se llama con el scheduler corriendo (el SDK atiende el
  USB por interrupciones en segundo plano).
- El mensaje "MCP251863 listo" se reimprime al detectar reconexión del
  terminal (`stdio_usb_connected()`), porque los `printf` sin terminal
  abierto se pierden.
- `FreeRTOSConfig.h` requiere `INCLUDE_vTaskDelay 1`.
- `CMakeLists.txt` enlaza `hardware_spi` y `hardware_pio`.

---

## 6. Cómo modificar comportamientos comunes

| Cambio | Dónde |
|---|---|
| Velocidad del bus | `CAN_500K_2M` en `CANFD_Loopback_Init()` (enum `CAN_BITTIME_SETUP` de `drv_canfdspi_defines.h`) |
| ID de la respuesta | `LOOPBACK_RESPONSE_ID` en `can_loopback.c` |
| Contenido de la respuesta | `send_response()` |
| Filtrar solo ciertos IDs | `fObj`/`mObj` en `CANFD_Loopback_Init()` (filtro y máscara) |
| Respuesta en FD+BRS | `txObj.bF.ctrl.FDF/BRS = 1` en `send_response()` (requiere resolver primero el ajuste de SSP para TX a 2M) |
| Pines / otra placa | `common.h` |
| Periodo del heartbeat | constante 5000 en `main.c` |

---

## 7. Formato de salida por el puerto serie USB

```
MCP251863: SPI OK a 15625000 Hz
MCP251863: SYSCLK medido ~40010000 Hz -> tabla 40MHz
Sonda TX: flancos TXD(GP22)=20, RXD(GP21)=0 en 30 ms
MCP251863 listo: CAN FD 500k/2M, loopback con ID 0
MCP251863 modo=NORMAL TEC=0 REC=0 err=0x00 sysclk=40010000Hz tabla=40M sonda[TXD=20 RXD=0] | CAN FD 500k/2M, loopback ID 0, recibidos=1
RX #1 ID=0x123 DLC=4 datos: 11 22 33 44
```

- La sonda con pocos flancos y RXD=0 es **normal en bus sano**: la trama se
  confirma al primer intento y el bus queda en silencio.
- El puerto es USB-CDC nativo: el baudrate del terminal es irrelevante
  (⚠️ excepto 1200, que reinicia el Pico a BOOTSEL).
