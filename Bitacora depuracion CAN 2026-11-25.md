# Bitácora de depuración CAN — 25 de noviembre de 2026

Registro de la sesión de diagnóstico del enlace CAN FD entre el **Raspberry Pi
Pico + CANPico 2 (MCP251863)** y la PC con el adaptador **WeAct USB2CANFDV1**
controlado desde **Cangaroo** (interfaz `COM6 SLCAN 500Kbps,87.5% / BRS:2Mbps,75.0%`).

Proyecto: SenTecCAN · Firmware: loopback CAN FD 500k/2M con respuesta en ID 0.

---

## 1. Síntoma inicial

- El monitor serie mostraba `MCP251863: fallo de inicializacion, reintentando...`.
- Al enviar desde Cangaroo: error **"COM6 tx fail"** y el Pico nunca recibía nada
  (`recibidos=0`).

---

## 2. Herramientas de diagnóstico agregadas al firmware

Durante la sesión se instrumentó el firmware para diagnosticar cada capa del
enlace (todas estas herramientas quedan disponibles en `canfd/can_loopback.c`):

| Herramienta | Qué hace | Qué reveló |
|---|---|---|
| **Fallback de velocidad SPI** (17→8→4→2→1 MHz) con prueba de RAM | Detecta la velocidad SPI máxima confiable y la presencia del chip | SPI OK a 15.625 MHz real; el chip responde |
| **Espera con timeout del cambio de modo** (`set_mode_wait`) | La transición a modo normal requiere bus en reposo; antes se verificaba sin esperar | Corrigió una condición de carrera: a SPI rápido el modo se leía antes de completarse |
| **Medición del SYSCLK real por PIO** (contador de flancos en CLKO/GP4 = SYSCLK÷10) | Mide el cristal real del MCP251863 y elige la tabla de bit timing automáticamente | **SYSCLK ≈ 40.01 MHz confirmado** → nuestro bit timing 500k/2M siempre fue correcto |
| **Diagnóstico de bus por fase** (registro CiBDIAG1 en el heartbeat) | Separa errores de fase nominal (N) y de datos (D) | Errores `N[bit0, crc]` y `D[bit0, form]` → tramas corruptas y dominantes que no aparecen |
| **Trama de prueba periódica** (ID 0x555 clásica cada 5 s) | Prueba la dirección Pico → PC | Cangaroo nunca la vio; apareció `ack=1` y `txbo=1` (bus-off) → el TX del Pico no llega al bus |
| **Escáner de bitrates** (125k/250k/500k/1M en modo escucha pasiva) | Detecta la velocidad real a la que transmite la PC | **500k: tramas válidas recibidas** → cableado, terminación y bitrate correctos; la recepción funciona |
| **Autotest de loopback interno/externo** al arrancar | Interno: solo el controlador; externo: TXCAN→transceptor→bus→RXD | **Interno OK, externo FALLA** → el camino de transmisión se corta entre el controlador y el transceptor |

El heartbeat quedó enriquecido; formato actual:

```
MCP251863 modo=NORMAL TEC=0 REC=0 err=0x00 sysclk=40008000Hz tabla=40M autotest[int=OK ext=FALLA] | CAN FD 500k/2M, loopback ID 0, recibidos=0
  diag N[bit0=. bit1=. ack=. form=. stuff=. crc=.] D[bit0=. bit1=. form=. stuff=. crc=.] txbo=.
```

---

## 3. Hallazgos (en orden cronológico)

1. **Condición de carrera en el init**: con SPI a 15.6 MHz, el modo de operación
   se verificaba microsegundos después de solicitarlo. Se agregó espera con
   timeout (hasta 200 ms). → El chip entró en modo NORMAL.

2. **El reloj del controlador es correcto**: la medición por PIO del pin CLKO
   dio consistentemente ~40.00–40.03 MHz. Se descartó un cristal equivocado.

3. **La recepción funciona**: en modo escucha pasiva a 500k el Pico decodifica
   limpiamente las tramas de Cangaroo. Cableado CANH/CANL, terminación y
   bitrate nominal: correctos.

4. **La transmisión no llega al bus**: todos los intentos de TX del Pico
   producen `bit0` (envía dominante, lee recesivo), nunca hay ACK y el nodo
   termina en bus-off. El autotest confirmó: loopback interno OK, externo FALLA.

5. **Análisis del PCB del CANPico 2** (archivo KiCad oficial
   `CANPico/pcb/rev2/CANPico_251863.kicad_pcb` del repositorio
   [kentindell/canhack](https://github.com/kentindell/canhack)):
   - En el MCP251863, la salida **TXCAN** del controlador (pad 15) y la entrada
     **TXD** del transceptor (pad 23) son pines separados.
   - La placa los une a través del **jumper JP4 ("Tx En")**, un header de
     2 pines de 2.54 mm junto al conector del bus (igual que JP5 = terminación).
   - La red `/Tx` tiene un **pull-up R1 a 3.3 V**: sin JP4 el transceptor queda
     en recesivo permanente (placa "solo escucha" por hardware).
   - `STBY` del transceptor → GP3 del Pico (el firmware lo pone en 0 =
     transceptor habilitado). Conexión directa verificada en el PCB.
   - `RXD` (pad 28) → `RXCAN` (pad 16) es conexión directa, por eso la
     recepción siempre funcionó.

6. **El usuario confirma que ambos jumpers (Tx En y Term) siempre estuvieron
   puestos** → el jumper no era el (único) problema.

7. **El autotest externo resultó inconcluso**: el chip se queda atascado en
   `modo=2` (loopback interno) al intentar pasar a loopback externo. Causa
   probable: **Cangaroo con Send Repeat satura el bus** (el WeAct retransmite
   sin parar al no recibir ACK) y el MCP necesita ver el bus en reposo para
   completar el cambio de modo. Se mejoró el autotest para distinguir
   `NO-MODO (bus ocupado?)` de `FALLA` real, y se agregó
   `DRV_CANFDSPI_TransmitAbortAll` tras cada prueba (una trama pendiente sin
   ACK bloqueaba los reintentos de inicialización).

---

## 4. Cambios de código del día

### `canfd/can_loopback.c`
- Prueba de presencia SPI con velocidades decrecientes y reporte de RAM leída.
- Medición del SYSCLK por PIO (`measure_clko_hz`) y selección automática de la
  tabla de bit timing (40/20/10 MHz).
- `set_mode_wait()`: cambios de modo con espera y timeout.
- Autotest de loopback interno/externo al inicializar, con aborto de
  transmisiones pendientes y distinción NO-MODO / FALLA / OK.
- `CANFD_Loopback_StatusPrint()`: heartbeat con TEC/REC, SYSCLK, tabla,
  resultado del autotest y diagnóstico por fase (CiBDIAG1).
- `CANFD_Loopback_SendTestFrame()`: trama clásica ID 0x555 cada 5 s.
- `CANFD_Loopback_ScanBitrates()`: escáner de bitrates en escucha pasiva.
- GPIO0/GPIO1 del MCP251863 como entradas GPIO (alineado con el SDK oficial de
  Canis) en lugar de salidas de interrupción.

### `canfd/drv_spi.c` / `drv_spi.h`
- `DRV_SPI_SetBaudrate()` para el fallback de velocidad.
- Pull-up en MISO (diagnóstico de chip ausente: lectura 0xFF vs 0x00).

### `canfd/common.h`
- `CANFD_CLKO_PIN` (GP4) para la medición de reloj.

### `main.c`
- Heartbeat cada 5 s + trama de prueba 0x555.
- Escáner de bitrates automático si no se recibe nada en 30 s.

### `CMakeLists.txt`
- Se agregó `hardware_pio`.

---

## 5. Estado al cierre de la sesión

- ✅ SPI, chip, reloj (40 MHz), bit timing (500k/2M), recepción y terminación:
  **verificados y correctos**.
- ✅ Los dos WeAct funcionan entre sí con Cangaroo (lado PC operativo).
- ❌ La transmisión del MCP251863 no aparece en el bus (sin ACK, bus-off),
  pese a que el jumper Tx En está colocado.
- ⏳ Pendiente (prueba definitiva): **reiniciar el Pico con el bus en silencio**
  (sin Send Repeat de Cangaroo) y leer el autotest:
  - `externo=OK` → el camino TX funciona; el fallo anterior era el bus saturado.
    Probar entonces el loopback enviando una sola trama desde Cangaroo.
  - `externo=FALLA` → el jumper Tx En no hace contacto: reasentarlo/limpiarlo o
    probar otro jumper; verificar continuidad con multímetro.
  - `externo=NO-MODO` → repetir con CANH/CANL desconectados (placa aislada).
- ⏳ Verificar que no haya nada conectado al header J2 (Tx/Rx/H/L/TRIG), que
  podría cargar la línea TXD.

---

## 6. Referencias usadas hoy

- PCB oficial CANPico 2: <https://github.com/kentindell/canhack/tree/master/CANPico/pcb/rev2>
- SDK C oficial de Canis (pinout e IOCON de referencia): <https://github.com/kentindell/canis-can-sdk>
- Manual de hardware CANPico: <https://github.com/kentindell/canhack/tree/master/CANPico/docs>
