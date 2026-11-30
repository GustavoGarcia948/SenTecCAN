/*******************************************************************************
  Loopback CAN FD con el MCP251863 para SenTecCAN.

  Funcionamiento:
    - Recibe cualquier trama CAN/CAN FD del bus (enviada desde la PC a traves
      del adaptador WeAct USB2CANFDV1).
    - Responde con CAN ID 0 y 8 bytes de datos:
        bytes 0-3: los primeros 4 bytes recibidos de la PC (eco)
        bytes 4-7: respuesta del Pico (contador de mensajes, little-endian)

  Bus: 500 kbit/s nominal + 2 Mbit/s de datos (CAN FD), cristal de 40 MHz.
 *******************************************************************************/

#ifndef CAN_LOOPBACK_H_
#define CAN_LOOPBACK_H_

#include <stdbool.h>

//! Inicializa SPI y el MCP251863. Devuelve true si el chip quedo en modo normal.
bool CANFD_Loopback_Init(void);

//! Drena el FIFO de recepcion y responde cada mensaje. Llamar periodicamente.
void CANFD_Loopback_Poll(void);

//! Total de mensajes CAN recibidos desde el arranque.
unsigned long CANFD_Loopback_RxCount(void);

//! Imprime el estado del chip: modo de operacion, contadores de error y RX.
void CANFD_Loopback_StatusPrint(void);

//! Escanea bitrates nominales en modo escucha pasiva y reporta coincidencias.
//! Herramienta de diagnostico; interrumpe la operacion normal ~10 s.
void CANFD_Loopback_ScanBitrates(void);

#endif // CAN_LOOPBACK_H_
