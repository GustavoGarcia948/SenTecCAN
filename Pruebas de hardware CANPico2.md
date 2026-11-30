# Pruebas de hardware — CANPico 2 (MCP251863) + Raspberry Pi Pico

Checklist de verificación física con **multímetro** y **osciloscopio** para
descartar problemas de hardware en el enlace CAN FD. Complementa la
[bitácora del 25/11/2026](<./Bitacora depuracion CAN 2026-11-25.md>).

> ⚠️ Las pruebas de **continuidad (sección A)** se hacen **sin alimentación**
> (USB desconectado). Las de **voltaje (B)** y **osciloscopio (C)** con el
> firmware corriendo.

---

## Puntos de prueba y referencia de pines

### Header J2 de la CANPico (puntos de prueba accesibles)

El header **J2** expone las señales clave — úsalo en lugar de los pines SSOP
del chip (son muy pequeños):

| Pin J2 | Señal | Descripción |
|---|---|---|
| H | CANH | Línea alta del bus |
| L | CANL | Línea baja del bus |
| Tx | /Tx (TXD) | Entrada TX del transceptor (lado transceptor de JP4) |
| Rx | /Rx (RXD) | Salida RX del transceptor (= RXCAN del controlador) |
| TRIG | GP2 | Señal de disparo (no usada por este firmware) |
| GND | GND | Tierra |

### MCP251863 (U2, SSOP-28) — solo si hay que medir en el chip

| Pad | Señal | Conectado a |
|---|---|---|
| 1 | VIO | 3.3 V |
| 3 / 4 | CANL / CANH | Terminal J1 del bus |
| 5 | STBY | GP3 del Pico |
| 9 | SCK | GP10 |
| 10 | SDI (MOSI) | GP11 |
| 11 | SDO (MISO) | GP8 |
| 13 | nCS | GP6 |
| 14 | VDD | 3.3 V |
| 15 | TXCAN (salida del controlador) | JP4 pin lado chip |
| 16 | RXCAN (entrada del controlador) | /Rx (directo a RXD pad 28) |
| 18 | CLKO/SOF | GP4 (vía JP1) |
| 19 | nINT | GP5 |
| 22 / 24 | VSS / GND | GND |
| 23 | TXD (entrada del transceptor) | /Tx = J2.Tx = JP4 pin lado bus |
| 25 | VCC (transceptor) | **5 V** |
| 28 | RXD (salida del transceptor) | /Rx = J2.Rx |

### Pines físicos del Pico (para continuidad)

| GPIO | Pin físico | Función CAN |
|---|---|---|
| GP3 | 5 | STBY |
| GP4 | 6 | CLKO/SOF |
| GP5 | 7 | nINT |
| GP6 | 9 | nCS |
| GP8 | 11 | MISO (SDO) |
| GP10 | 14 | SCK |
| GP11 | 15 | MOSI (SDI) |
| GP21 | 27 | /Rx (vía JP3, cerrado de fábrica) |
| GP22 | 29 | /Tx (vía JP2, cerrado de fábrica) |
| 3V3 | 36 | Alimentación lógica |
| VBUS | 40 | 5 V del USB |
| GND | 3, 8, 13, 18, 23, 28, 33, 38 | Tierra |

---

## A. Continuidad (multímetro en modo continuidad, SIN alimentación)

### A.1 Tierra común
- [ ] GND del Pico (pin 3) ↔ GND del header J2 de la CANPico → **debe pitar**
- [ ] GND del Pico ↔ GND/pinza del WeAct USB2CANFDV1 → **debe pitar**
  - *Si falla:* sin referencia común el bus no funciona; revisar cables/headers.

### A.2 Bus SPI (Pico ↔ controlador)
Entre el pin físico del Pico y el pad del chip (o un punto intermedio de la pista):
- [ ] Pin 14 (GP10) ↔ U2 pad 9 (SCK)
- [ ] Pin 15 (GP11) ↔ U2 pad 10 (SDI)
- [ ] Pin 11 (GP8) ↔ U2 pad 11 (SDO)
- [ ] Pin 9 (GP6) ↔ U2 pad 13 (nCS)
- [ ] Pin 7 (GP5) ↔ U2 pad 19 (nINT)
- [ ] Pin 5 (GP3) ↔ U2 pad 5 (STBY)
  - *Nota:* el SPI ya está verificado funcionalmente (prueba de RAM OK), estas
    mediciones son opcionales. STBY y nINT sí vale la pena confirmarlos.

### A.3 Jumper Tx En (JP4) — **prueba crítica**
- [ ] Con el jumper **puesto**: continuidad entre los **dos pines del header JP4**
  → **debe pitar**. *Si no pita: jumper defectuoso u oxidado — reemplazarlo.*
- [ ] Con el jumper puesto: continuidad entre **U2 pad 15 (TXCAN)** y
  **J2 pin Tx** → **debe pitar**. *Confirma todo el camino controlador→transceptor.*
- [ ] Retira y recoloca el jumper un par de veces (limpia contactos) y repite.

### A.4 Terminación (JP5)
- [ ] Multímetro en ohms entre **J2.H y J2.L**, CANPico **sola** (WeAct
  desconectado), jumper Term puesto → **~120 Ω**
- [ ] Con el WeAct conectado y su terminador activado → **~60 Ω**
  - *Si da ~120 Ω con todo conectado:* el terminador del WeAct no está activo.
  - *Si da infinito:* jumper Term sin contacto o cable del bus abierto.

### A.5 Cableado del bus (no cruzado)
- [ ] Continuidad **J2.H (o terminal H de J1) ↔ terminal CANH del WeAct**
- [ ] Continuidad **J2.L ↔ terminal CANL del WeAct**
- [ ] **NO** debe haber continuidad H↔L (sin contar los ~60-120 Ω de terminación)
  - *Si H llega a CANL del WeAct:* bus cruzado — intercambiar.

### A.6 Pull-up R1 de la línea Tx
- [ ] Ohms entre **J2.Tx y 3V3 del Pico (pin 36)** → valor de R1 (típico 1–10 kΩ)
  - *Si da infinito:* R1 abierta (el TXD quedaría flotante).

### A.7 Header J2 libre
- [ ] Verificar visualmente que **no hay nada conectado en J2** (cables,
  analizador, protoboard) que pueda cargar las líneas Tx/Rx.

---

## B. Voltajes DC (multímetro, firmware corriendo, bus en reposo)

| # | Punto | Esperado | Si falla |
|---|---|---|---|
| B.1 | 3V3 del Pico (pin 36) vs GND | 3.3 V | Problema de alimentación del Pico |
| B.2 | **U2 pad 25 (VCC transceptor) vs GND** | **5.0 V** | ⚠️ **Sin 5 V el transmisor CAN no funciona.** Verificar que VBUS (pin 40) llegue a la CANPico |
| B.3 | U2 pad 14/1 (VDD/VIO) vs GND | 3.3 V | Alimentación lógica del controlador |
| B.4 | **GP3 / U2 pad 5 (STBY)** vs GND | **≈ 0 V** | Si ≈3.3 V: transceptor en standby (TX deshabilitado). Firmware o soldadura de GP3 |
| B.5 | **J2.Tx (jumper Tx En)** vs GND | ≈ 3.3 V en reposo (recesivo por R1) | Si ≈0 V fijo: línea en corto o controlador reteniendo dominante |
| B.6 | Medir B.5 en **ambos pines de JP4** | Iguales (≈3.3 V) | Si difieren con jumper puesto: **falso contacto en JP4** |
| B.7 | J2.Rx vs GND | ≈ 3.3 V en reposo | Si 0 V fijo: bus en dominante permanente o RXD dañado |
| B.8 | J2.H vs GND / J2.L vs GND | ≈ 2.5 V cada una (recesivo) | ≈0 V o ≈5 V fijos: corto a GND/VCC o transceptor dañado |
| B.9 | GP5 (nINT) vs GND | ≈ 3.3 V (sin eventos) | 0 V permanente: interrupción atascada |

---

## C. Osciloscopio (firmware corriendo)

> El firmware transmite una trama de prueba **ID 0x555 cada 5 s** y reintenta
> el autotest continuamente — hay actividad periódica garantizada para disparar
> el osciloscopio. Un bit nominal a 500 kbit/s dura **2 µs**.

| # | Punto | Qué esperar | Si falla |
|---|---|---|---|
| C.1 | GP4 (CLKO) | Cuadrada de **4 MHz** (SYSCLK/10), 0–3.3 V | Ya verificado por firmware (~40 MHz); si no está: JP1 abierto (no crítico) |
| C.2 | GP10 (SCK) | Ráfagas SPI de ~15.6 MHz periódicas | Sin ráfagas: firmware detenido |
| C.3 | **U2 pad 15 (TXCAN)** — lado chip de JP4 | Pulsos hacia 0 V (bits dominantes, 2 µs) cada vez que el Pico transmite | Sin pulsos: el controlador no intenta transmitir (firmware) |
| C.4 | **J2.Tx** — lado transceptor de JP4 | **Misma señal que C.3** | Si C.3 tiene señal y C.4 no: **JP4 sin contacto real** ← prueba decisiva |
| C.5 | **J2.H y J2.L** (o diferencial H–L) durante los pulsos de C.4 | Dominante: H sube ~3.5 V, L baja ~1.5 V (diferencial ~2 V) | Si C.4 tiene señal pero H/L no se mueven: **transceptor no transmite** → revisar B.2 (5 V) y B.4 (STBY) |
| C.6 | J2.Rx con Cangaroo enviando | Tren de bits de las tramas del WeAct | Sin señal: problema del lado WeAct/bus |
| C.7 | Ancho del bit en C.6 | **2.0 µs** por bit nominal | Otro ancho: el WeAct no está a 500k |
| C.8 | J2.Rx durante C.4 (el Pico transmitiendo) | La misma trama reflejada (eco del bus) | TX llega al bus pero no regresa: RXD dañado |

### Secuencia recomendada con osciloscopio

1. **C.3 → C.4 → C.5 → C.8** en ese orden: sigue la señal TX desde el
   controlador hasta el bus y de regreso. El primer punto donde la señal
   desaparece es el componente/contacto defectuoso.
2. Con dos canales: CH1 en J2.Tx y CH2 en J2.Rx — en una transmisión sana ambas
   son casi idénticas (Rx con ~100-300 ns de retardo).

---

## D. Pruebas funcionales ya integradas en el firmware (referencia)

- [ ] Heartbeat: `sysclk≈40 MHz, tabla=40M` (reloj correcto)
- [ ] `SPI OK a 15625000 Hz` (chip presente)
- [ ] Autotest `interno=OK` (controlador sano)
- [ ] Autotest `externo=OK` **con el bus en silencio** (camino TX completo)
- [ ] Escáner: `500k: N tramas validas <-- COINCIDE` (recepción y bitrate)
- [ ] En Cangaroo: tramas `0x555` cada 5 s (TX Pico→PC)
- [ ] Loopback completo: enviar `0x123 / 11 22 33 44` y recibir `ID 0x000`
      con `11 22 33 44 + contador`

---

## Diagnóstico rápido según resultados

| Síntoma medido | Causa más probable |
|---|---|
| A.3 sin continuidad | Jumper Tx En defectuoso |
| B.2 sin 5 V | VBUS no llega al transceptor → TX muerto, RX parcial |
| B.4 con 3.3 V | Transceptor en standby (GP3/firmware/soldadura) |
| C.3 sí / C.4 no | JP4 falso contacto |
| C.4 sí / C.5 no | Transceptor no transmite (5 V, STBY o chip dañado) |
| C.5 sí / Cangaroo no ve nada | Problema en el WeAct o en el cableado del bus |
| B.8 ≠ 2.5 V en reposo | Corto en el bus o transceptor dañado |
