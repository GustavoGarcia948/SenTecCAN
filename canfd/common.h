/*******************************************************************************
  Configuracion de placa para la Canis Labs CANPico (rev 1 y rev 2) con
  controlador MCP251863/MCP2518FD (MCP2518FD + ATA6563) en SenTecCAN.

  Pinout fijo de la CANPico (fuente: SDK oficial canis-can-sdk,
  mcp25xxfd/rp2/mcp25xxfd-rp2.h):
    SPI:   spi1
    MISO (SDO del MCP) -> GP8
    nINT               -> GP5
    nCS                -> GP6
    SCK                -> GP10
    MOSI (SDI del MCP) -> GP11
    XSTBY transceptor  -> GP3 (en bajo = transceptor habilitado)
  Cristal de la placa: 40 MHz
 *******************************************************************************/

#ifndef COMMON_H_
#define COMMON_H_

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/spi.h"

// Pines de la CANPico (SPI1)
#define CANFD_XSTBY_PIN 3
#define CANFD_CLKO_PIN  4   // CLK0/SOF del MCP251863 (tras reset: SYSCLK/10)
#define CANFD_INT_PIN   5
#define CANFD_CS_PIN    6
#define CANFD_MISO_PIN  8
#define CANFD_SCK_PIN   10
#define CANFD_MOSI_PIN  11

#define CANFD_SPI_DEVICE spi1

// Lineas TXD/RXD del transceptor, accesibles desde el Pico (via JP2/JP3,
// puenteados de fabrica). Se usan como sonda de diagnostico.
#define CANFD_TXD_PROBE_PIN 22
#define CANFD_RXD_PROBE_PIN 21

// Indice logico del unico MCP251863 en el bus SPI
#define CANFD_SPI_INDEX 0

// Velocidad SPI: maximo del MCP2518FD = 17 MHz
// (FSCK <= 0.85 * FSYSCLK/2 con cristal de 40 MHz). Validado en la CANPico.
#define CANFD_SPI_BAUDRATE 17000000

#endif // COMMON_H_
