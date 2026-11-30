/*******************************************************************************
  Driver SPI para el MCP251863 sobre Raspberry Pi Pico (RP2040).
  Basado en el port del API oficial MCP251xFD de Microchip.
 *******************************************************************************/

#include "drv_spi.h"

void DRV_SPI_Initialize(void)
{
    spi_init(CANFD_SPI_DEVICE, CANFD_SPI_BAUDRATE);
    spi_set_format(CANFD_SPI_DEVICE, 8U, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);

    gpio_set_function(CANFD_MISO_PIN, GPIO_FUNC_SPI);
    gpio_set_function(CANFD_SCK_PIN, GPIO_FUNC_SPI);
    gpio_set_function(CANFD_MOSI_PIN, GPIO_FUNC_SPI);

    // Pull-up en MISO: si el chip no responde, la linea leera 0xFF (flotante)
    // en lugar de 0x00, lo que ayuda a diagnosticar el cableado.
    gpio_pull_up(CANFD_MISO_PIN);

    // Chip select manejado como GPIO, inactivo en alto
    gpio_init(CANFD_CS_PIN);
    gpio_set_dir(CANFD_CS_PIN, GPIO_OUT);
    gpio_put(CANFD_CS_PIN, 1);

    // nINT del MCP251863: entrada con pull-up (activo en bajo)
    gpio_init(CANFD_INT_PIN);
    gpio_set_dir(CANFD_INT_PIN, GPIO_IN);
    gpio_pull_up(CANFD_INT_PIN);

    // XSTBY del transceptor (CANPico): en bajo para habilitar CANH/CANL
    gpio_init(CANFD_XSTBY_PIN);
    gpio_set_dir(CANFD_XSTBY_PIN, GPIO_OUT);
    gpio_put(CANFD_XSTBY_PIN, 0);
}

int8_t DRV_SPI_TransferData(uint8_t spiSlaveDeviceIndex, uint8_t *SpiTxData,
                            uint8_t *SpiRxData, uint16_t spiTransferSize)
{
    (void)spiSlaveDeviceIndex; // Un solo MCP251863 en el bus

    gpio_put(CANFD_CS_PIN, 0);
    spi_write_read_blocking(CANFD_SPI_DEVICE, SpiTxData, SpiRxData, spiTransferSize);
    gpio_put(CANFD_CS_PIN, 1);

    return 0;
}

bool DRV_CANFD_IntPinActive(void)
{
    return gpio_get(CANFD_INT_PIN) == 0;
}

uint32_t DRV_SPI_SetBaudrate(uint32_t baudrate)
{
    return spi_set_baudrate(CANFD_SPI_DEVICE, baudrate);
}
