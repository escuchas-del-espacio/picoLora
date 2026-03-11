#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "sx126x_hal.h"
#include "sx126x_hal_pico.h"

#define PLR_SPI_SPEED_KHZ 500
#define PLR_SPI_SCK_PIN 2
#define PLR_SPI_TX_PIN 3
#define PLR_SPI_RX_PIN 4
#define PLR_SPI_CSN_PIN 5
#define PLR_RESET_PIN 6
#define PLR_BUSY_PIN 7

int main() {
    stdio_init_all();

    sx126x_hal_pico_context_t radioCtx = {.spiInst = spi0,
                                 .speedKHz = PLR_SPI_SPEED_KHZ,
                                 .sckPin = PLR_SPI_SCK_PIN,
                                 .txPin = PLR_SPI_TX_PIN,
                                 .rxPin = PLR_SPI_RX_PIN,
                                 .csnPin = PLR_SPI_CSN_PIN,
                                 .rstPin = PLR_RESET_PIN,
                                 .busyPin = PLR_BUSY_PIN};

    sx126x_hal_pico_init(&radioCtx);

    const void *ctx;
    uint8_t cmd = 0xC0;
    sx126x_hal_write(ctx, &cmd, 1, NULL, 0);

    return 0;
}
