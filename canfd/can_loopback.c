/*******************************************************************************
  Loopback CAN FD con el MCP251863 para SenTecCAN. Ver can_loopback.h.
 *******************************************************************************/

#include <stdio.h>
#include <string.h>

#include "hardware/pio.h"

#include "can_loopback.h"
#include "common.h"
#include "drv_spi.h"
#include "drv_canfdspi_api.h"

#define CANFD_TX_FIFO CAN_FIFO_CH1
#define CANFD_RX_FIFO CAN_FIFO_CH2

#define LOOPBACK_RESPONSE_ID  0x000 // CAN ID de la respuesta
#define LOOPBACK_RESPONSE_LEN 8

static uint32_t rx_count; // Contador de mensajes recibidos (respuesta del Pico)
static uint32_t sysclk_hz; // SYSCLK medido en el ultimo init
static CAN_SYSCLK_SPEED sysclk_sel = CAN_SYSCLK_40M; // Tabla seleccionada

static bool set_mode_wait(CAN_OPERATION_MODE reqMode);

static uint32_t probe_txd_edges, probe_rxd_edges; // Sonda TXD/RXD del ultimo init

// Cuenta flancos de subida en un pin durante cierto tiempo usando PIO.
static uint32_t measure_pin_edges(uint pin, uint32_t ms)
{
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_IN);

    PIO pio = pio0;
    uint sm = 0;

    uint16_t instructions[3];
    struct pio_program prog = {
        .instructions = instructions, .length = 3, .origin = -1
    };
    instructions[0] = pio_encode_wait_pin(false, 0);
    instructions[1] = pio_encode_wait_pin(true, 0);
    instructions[2] = pio_encode_nop(); // se parchea tras conocer el offset
    uint offset = pio_add_program(pio, &prog);
    pio->instr_mem[offset + 2] = pio_encode_jmp_x_dec(offset);

    pio_sm_config c = pio_get_default_sm_config();
    sm_config_set_wrap(&c, offset, offset + 2);
    sm_config_set_in_pins(&c, pin);
    pio_sm_init(pio, sm, offset, &c);

    // X = 0xFFFFFFFF (cuenta descendente de flancos)
    pio_sm_exec(pio, sm, pio_encode_mov_not(pio_x, pio_null));
    pio_sm_set_enabled(pio, sm, true);
    sleep_ms(ms);
    pio_sm_set_enabled(pio, sm, false);

    // Recupera X
    pio_sm_exec(pio, sm, pio_encode_mov(pio_isr, pio_x));
    pio_sm_exec(pio, sm, pio_encode_push(false, false));
    uint32_t x = pio_sm_get(pio, sm);
    pio_remove_program(pio, &prog, offset);

    return 0xFFFFFFFFu - x;
}

// Mide la frecuencia en el pin CLKO (GP4). Tras el reset, CLKO = SYSCLK / 10.
static uint32_t measure_clko_hz(void)
{
    return measure_pin_edges(CANFD_CLKO_PIN, 10) * 100; // flancos/10ms -> Hz
}

bool CANFD_Loopback_Init(void)
{
    DRV_SPI_Initialize();

    // Prueba de presencia con velocidades SPI decrecientes: escribe y lee un
    // patron en la RAM del chip; si ninguna velocidad funciona, el problema
    // es de conexion/alimentacion y se imprime lo leido para diagnostico.
    static const uint32_t spiSpeeds[] =
        {17000000, 8000000, 4000000, 2000000, 1000000};
    uint8_t ramTx[4] = {0xA5, 0x5A, 0xC3, 0x3C};
    uint8_t ramRx[4] = {0};
    bool spiOk = false;

    for (size_t s = 0; s < sizeof(spiSpeeds) / sizeof(spiSpeeds[0]); s++) {
        uint32_t actual = DRV_SPI_SetBaudrate(spiSpeeds[s]);

        // Reinicia el dispositivo (lo deja en modo configuracion)
        DRV_CANFDSPI_Reset(CANFD_SPI_INDEX);

        // Habilita ECC e inicializa la RAM de mensajes
        DRV_CANFDSPI_EccEnable(CANFD_SPI_INDEX);
        DRV_CANFDSPI_RamInit(CANFD_SPI_INDEX, 0xff);

        memset(ramRx, 0, sizeof(ramRx));
        DRV_CANFDSPI_WriteByteArray(CANFD_SPI_INDEX, cRAMADDR_START, ramTx, sizeof(ramTx));
        DRV_CANFDSPI_ReadByteArray(CANFD_SPI_INDEX, cRAMADDR_START, ramRx, sizeof(ramRx));
        if (memcmp(ramTx, ramRx, sizeof(ramTx)) == 0) {
            printf("MCP251863: SPI OK a %lu Hz\n", (unsigned long)actual);
            spiOk = true;
            break;
        }
        printf("MCP251863: sin respuesta a %lu Hz (RAM leida: %02X %02X %02X %02X)\n",
               (unsigned long)actual, ramRx[0], ramRx[1], ramRx[2], ramRx[3]);
    }
    if (!spiOk) {
        return false;
    }

    // Mide el reloj real del controlador por el pin CLKO (= SYSCLK/10 tras
    // reset) y selecciona la tabla de bit timing correspondiente.
    uint32_t sysclk = measure_clko_hz() * 10;
    CAN_SYSCLK_SPEED clkSel;
    if (sysclk > 30000000) {
        clkSel = CAN_SYSCLK_40M;
    } else if (sysclk > 15000000) {
        clkSel = CAN_SYSCLK_20M;
    } else if (sysclk > 7000000) {
        clkSel = CAN_SYSCLK_10M;
    } else {
        clkSel = CAN_SYSCLK_40M; // CLKO sin senal (puente cortado?): usar 40M
    }
    sysclk_hz = sysclk;
    sysclk_sel = clkSel;
    printf("MCP251863: SYSCLK medido ~%lu Hz -> tabla %s\n",
           (unsigned long)sysclk,
           (clkSel == CAN_SYSCLK_40M) ? "40MHz"
               : (clkSel == CAN_SYSCLK_20M) ? "20MHz" : "10MHz");

    // Configuracion general del controlador
    CAN_CONFIG config;
    DRV_CANFDSPI_ConfigureObjectReset(&config);
    config.IsoCrcEnable = 1;
    config.StoreInTEF = 0;
    DRV_CANFDSPI_Configure(CANFD_SPI_INDEX, &config);

    // FIFO de transmision: 7 mensajes de hasta 64 bytes
    CAN_TX_FIFO_CONFIG txConfig;
    DRV_CANFDSPI_TransmitChannelConfigureObjectReset(&txConfig);
    txConfig.FifoSize = 7;
    txConfig.PayLoadSize = CAN_PLSIZE_64;
    txConfig.TxPriority = 1;
    DRV_CANFDSPI_TransmitChannelConfigure(CANFD_SPI_INDEX, CANFD_TX_FIFO, &txConfig);

    // FIFO de recepcion: 15 mensajes de hasta 64 bytes
    CAN_RX_FIFO_CONFIG rxConfig;
    DRV_CANFDSPI_ReceiveChannelConfigureObjectReset(&rxConfig);
    rxConfig.FifoSize = 15;
    rxConfig.PayLoadSize = CAN_PLSIZE_64;
    DRV_CANFDSPI_ReceiveChannelConfigure(CANFD_SPI_INDEX, CANFD_RX_FIFO, &rxConfig);

    // Filtro 0 con mascara en cero: acepta cualquier ID (estandar y extendido)
    REG_CiFLTOBJ fObj;
    fObj.word = 0;
    DRV_CANFDSPI_FilterObjectConfigure(CANFD_SPI_INDEX, CAN_FILTER0, &fObj.bF);

    REG_CiMASK mObj;
    mObj.word = 0;
    DRV_CANFDSPI_FilterMaskConfigure(CANFD_SPI_INDEX, CAN_FILTER0, &mObj.bF);

    DRV_CANFDSPI_FilterToFifoLink(CANFD_SPI_INDEX, CAN_FILTER0, CANFD_RX_FIFO, true);

    // Bit timing: 500 kbit/s nominal + 2 Mbit/s de datos segun el SYSCLK medido
    DRV_CANFDSPI_BitTimeConfigure(CANFD_SPI_INDEX, CAN_500K_2M,
                                  CAN_SSP_MODE_AUTO, clkSel);

    // Pines GPIO0/GPIO1 del MCP251863 como entradas GPIO (igual que el SDK
    // oficial de Canis para la CANPico; en INT podrian interferir con la placa)
    DRV_CANFDSPI_GpioModeConfigure(CANFD_SPI_INDEX, GPIO_MODE_GPIO, GPIO_MODE_GPIO);
    DRV_CANFDSPI_GpioDirectionConfigure(CANFD_SPI_INDEX, GPIO_INPUT, GPIO_INPUT);
    DRV_CANFDSPI_ReceiveChannelEventEnable(CANFD_SPI_INDEX, CANFD_RX_FIFO,
                                           CAN_RX_FIFO_NOT_EMPTY_EVENT);
    DRV_CANFDSPI_ModuleEventEnable(CANFD_SPI_INDEX, CAN_RX_EVENT);

    // Modo normal CAN FD. La transicion requiere que el controlador detecte
    // el bus en reposo (11 bits recesivos), asi que se espera con timeout.
    DRV_CANFDSPI_OperationModeSelect(CANFD_SPI_INDEX, CAN_NORMAL_MODE);

    CAN_OPERATION_MODE mode = CAN_INVALID_MODE;
    for (int i = 0; i < 200; i++) {
        mode = DRV_CANFDSPI_OperationModeGet(CANFD_SPI_INDEX);
        if (mode == CAN_NORMAL_MODE) {
            break;
        }
        sleep_ms(1);
    }
    if (mode != CAN_NORMAL_MODE) {
        printf("MCP251863: no entro en modo normal (modo=%d)\n", (int)mode);
        return false;
    }

    // Sonda TXD/RXD (osciloscopio por software): transmite una trama y cuenta
    // flancos en las lineas fisicas TXD (GP22) y RXD (GP21) del transceptor.
    // Sin ACK, el controlador retransmite sin parar -> actividad continua.
    uint8_t probeTxd[4] = {0x55, 0xAA, 0x55, 0xAA};
    CAN_TX_MSGOBJ probeObj;
    memset(&probeObj, 0, sizeof(probeObj));
    probeObj.bF.id.SID = 0x555;
    probeObj.bF.ctrl.DLC = CAN_DLC_4;
    DRV_CANFDSPI_TransmitChannelLoad(CANFD_SPI_INDEX, CANFD_TX_FIFO, &probeObj,
                                     probeTxd, sizeof(probeTxd), true);

    probe_txd_edges = measure_pin_edges(CANFD_TXD_PROBE_PIN, 30);
    probe_rxd_edges = measure_pin_edges(CANFD_RXD_PROBE_PIN, 30);

    DRV_CANFDSPI_TransmitAbortAll(CANFD_SPI_INDEX);
    sleep_ms(2);

    printf("Sonda TX: flancos TXD(GP22)=%lu, RXD(GP21)=%lu en 30 ms\n",
           (unsigned long)probe_txd_edges, (unsigned long)probe_rxd_edges);

    return true;
}

static void send_response(const uint8_t *rxData, uint8_t rxNumBytes)
{
    uint8_t txd[LOOPBACK_RESPONSE_LEN] = {0};

    // Bytes 0-3: eco de los primeros 4 bytes recibidos de la PC
    uint8_t copyLen = (rxNumBytes < 4) ? rxNumBytes : 4;
    memcpy(txd, rxData, copyLen);

    // Bytes 4-7: respuesta del Pico (contador de mensajes, little-endian)
    txd[4] = (uint8_t)(rx_count & 0xFF);
    txd[5] = (uint8_t)((rx_count >> 8) & 0xFF);
    txd[6] = (uint8_t)((rx_count >> 16) & 0xFF);
    txd[7] = (uint8_t)((rx_count >> 24) & 0xFF);

    // Espera a que haya espacio en el FIFO de transmision
    CAN_TX_FIFO_EVENT txFlags;
    do {
        DRV_CANFDSPI_TransmitChannelEventGet(CANFD_SPI_INDEX, CANFD_TX_FIFO, &txFlags);
    } while (!(txFlags & CAN_TX_FIFO_NOT_FULL_EVENT));

    CAN_TX_MSGOBJ txObj;
    memset(&txObj, 0, sizeof(txObj));
    txObj.bF.id.SID = LOOPBACK_RESPONSE_ID;
    txObj.bF.ctrl.DLC = CAN_DLC_8;
    txObj.bF.ctrl.IDE = 0; // ID estandar
    // Trama CAN clasica: la TX FD+BRS a 2M presenta errores de fase de datos
    // en esta placa (pendiente de ajuste de SSP); 8 bytes caben en clasico.
    txObj.bF.ctrl.FDF = 0;
    txObj.bF.ctrl.BRS = 0;

    DRV_CANFDSPI_TransmitChannelLoad(CANFD_SPI_INDEX, CANFD_TX_FIFO, &txObj,
                                     txd, LOOPBACK_RESPONSE_LEN, true);
}

unsigned long CANFD_Loopback_RxCount(void)
{
    return rx_count;
}

void CANFD_Loopback_StatusPrint(void)
{
    CAN_OPERATION_MODE mode = DRV_CANFDSPI_OperationModeGet(CANFD_SPI_INDEX);

    uint8_t tec = 0, rec = 0;
    CAN_ERROR_STATE errorFlags = 0;
    DRV_CANFDSPI_ErrorCountStateGet(CANFD_SPI_INDEX, &tec, &rec, &errorFlags);

    // Diagnostico por fase: N* = fase nominal (500k), D* = fase de datos (2M)
    CAN_BUS_DIAGNOSTIC bd;
    memset(&bd, 0, sizeof(bd));
    DRV_CANFDSPI_BusDiagnosticsGet(CANFD_SPI_INDEX, &bd);
    DRV_CANFDSPI_BusDiagnosticsClear(CANFD_SPI_INDEX);

    printf("MCP251863 modo=%s TEC=%u REC=%u err=0x%02X sysclk=%luHz tabla=%s "
           "sonda[TXD=%lu RXD=%lu] | CAN FD 500k/2M, loopback ID 0, recibidos=%lu\n",
           (mode == CAN_NORMAL_MODE) ? "NORMAL" : "OTRO",
           (unsigned)tec, (unsigned)rec, (unsigned)errorFlags,
           (unsigned long)sysclk_hz,
           (sysclk_sel == CAN_SYSCLK_40M) ? "40M"
               : (sysclk_sel == CAN_SYSCLK_20M) ? "20M" : "10M",
           (unsigned long)probe_txd_edges,
           (unsigned long)probe_rxd_edges,
           rx_count);

    if (bd.word[1] != 0) {
        printf("  diag N[bit0=%u bit1=%u ack=%u form=%u stuff=%u crc=%u] "
               "D[bit0=%u bit1=%u form=%u stuff=%u crc=%u] txbo=%u\n",
               bd.bF.flag.NBIT0_ERR, bd.bF.flag.NBIT1_ERR, bd.bF.flag.NACK_ERR,
               bd.bF.flag.NFORM_ERR, bd.bF.flag.NSTUFF_ERR, bd.bF.flag.NCRC_ERR,
               bd.bF.flag.DBIT0_ERR, bd.bF.flag.DBIT1_ERR,
               bd.bF.flag.DFORM_ERR, bd.bF.flag.DSTUFF_ERR, bd.bF.flag.DCRC_ERR,
               bd.bF.flag.TXBO_ERR);
    }
}

static bool set_mode_wait(CAN_OPERATION_MODE reqMode)
{
    DRV_CANFDSPI_OperationModeSelect(CANFD_SPI_INDEX, reqMode);
    for (int i = 0; i < 200; i++) {
        if (DRV_CANFDSPI_OperationModeGet(CANFD_SPI_INDEX) == reqMode) {
            return true;
        }
        sleep_ms(1);
    }
    return false;
}

void CANFD_Loopback_ScanBitrates(void)
{
    static const struct {
        CAN_BITTIME_SETUP bt;
        const char *name;
    } candidates[] = {
        {CAN_125K_500K, "125k"},
        {CAN_250K_2M, "250k"},
        {CAN_500K_2M, "500k"},
        {CAN_1000K_4M, "1000k"},
    };

    printf("Escaneo de bitrate nominal (escucha pasiva, ~2.5 s por velocidad):\n");

    CAN_RX_MSGOBJ rxObj;
    uint8_t rxd[MAX_DATA_BYTES];

    for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
        set_mode_wait(CAN_CONFIGURATION_MODE);
        DRV_CANFDSPI_BitTimeConfigure(CANFD_SPI_INDEX, candidates[i].bt,
                                      CAN_SSP_MODE_AUTO, sysclk_sel);
        set_mode_wait(CAN_LISTEN_ONLY_MODE);

        // Drena lo que hubiera pendiente y cuenta tramas validas por 2.5 s
        uint32_t frames = 0;
        CAN_RX_FIFO_EVENT rxFlags;
        DRV_CANFDSPI_ReceiveChannelEventGet(CANFD_SPI_INDEX, CANFD_RX_FIFO, &rxFlags);
        while (rxFlags & CAN_RX_FIFO_NOT_EMPTY_EVENT) {
            DRV_CANFDSPI_ReceiveMessageGet(CANFD_SPI_INDEX, CANFD_RX_FIFO,
                                           &rxObj, rxd, MAX_DATA_BYTES);
            DRV_CANFDSPI_ReceiveChannelEventGet(CANFD_SPI_INDEX, CANFD_RX_FIFO, &rxFlags);
        }

        for (int t = 0; t < 250; t++) {
            sleep_ms(10);
            DRV_CANFDSPI_ReceiveChannelEventGet(CANFD_SPI_INDEX, CANFD_RX_FIFO, &rxFlags);
            while (rxFlags & CAN_RX_FIFO_NOT_EMPTY_EVENT) {
                DRV_CANFDSPI_ReceiveMessageGet(CANFD_SPI_INDEX, CANFD_RX_FIFO,
                                               &rxObj, rxd, MAX_DATA_BYTES);
                frames++;
                DRV_CANFDSPI_ReceiveChannelEventGet(CANFD_SPI_INDEX, CANFD_RX_FIFO,
                                                    &rxFlags);
            }
        }
        printf("  %s: %lu tramas validas%s\n", candidates[i].name,
               (unsigned long)frames, frames ? "  <-- COINCIDE" : "");
    }

    // Restaura la configuracion de trabajo (500k/2M, modo normal)
    set_mode_wait(CAN_CONFIGURATION_MODE);
    DRV_CANFDSPI_BitTimeConfigure(CANFD_SPI_INDEX, CAN_500K_2M,
                                  CAN_SSP_MODE_AUTO, sysclk_sel);
    set_mode_wait(CAN_NORMAL_MODE);
    printf("Escaneo terminado; de vuelta en 500k/2M modo normal.\n");
}

void CANFD_Loopback_Poll(void)
{
    CAN_RX_FIFO_EVENT rxFlags;
    CAN_RX_MSGOBJ rxObj;
    uint8_t rxd[MAX_DATA_BYTES];

    while (true) {
        DRV_CANFDSPI_ReceiveChannelEventGet(CANFD_SPI_INDEX, CANFD_RX_FIFO, &rxFlags);
        if (!(rxFlags & CAN_RX_FIFO_NOT_EMPTY_EVENT)) {
            break;
        }

        DRV_CANFDSPI_ReceiveMessageGet(CANFD_SPI_INDEX, CANFD_RX_FIFO,
                                       &rxObj, rxd, MAX_DATA_BYTES);
        rx_count++;

        uint8_t rxNumBytes = (uint8_t)DRV_CANFDSPI_DlcToDataBytes(
            (CAN_DLC)rxObj.bF.ctrl.DLC);

        printf("RX #%lu ID=0x%03X DLC=%u datos:", (unsigned long)rx_count,
               (unsigned)rxObj.bF.id.SID, (unsigned)rxNumBytes);
        for (uint8_t i = 0; i < rxNumBytes && i < 8; i++) {
            printf(" %02X", rxd[i]);
        }
        printf("\n");

        send_response(rxd, rxNumBytes);
    }
}
