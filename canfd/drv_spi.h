/*******************************************************************************
  Driver SPI para el MCP251863 sobre Raspberry Pi Pico (RP2040).
  Implementa la interfaz requerida por el API drv_canfdspi de Microchip.
 *******************************************************************************/

#ifndef _DRV_SPI_H
#define _DRV_SPI_H

#include "common.h"

#define SPI_DEFAULT_BUFFER_LENGTH 96

// Ancla de codigo para puntos de interrupcion
#define Nop() asm("nop")

//! Inicializacion del SPI y del pin INT
void DRV_SPI_Initialize(void);

//! Transferencia de lectura/escritura SPI (CS manejado por GPIO)
int8_t DRV_SPI_TransferData(uint8_t spiSlaveDeviceIndex, uint8_t *SpiTxData,
                            uint8_t *SpiRxData, uint16_t spiTransferSize);

//! Cambia la velocidad del SPI; devuelve la velocidad real configurada
uint32_t DRV_SPI_SetBaudrate(uint32_t baudrate);

//! true si el pin nINT del MCP251863 esta activo (bajo)
bool DRV_CANFD_IntPinActive(void);

#endif // _DRV_SPI_H
