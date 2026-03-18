#include "hardware/spi.h"
#include "pico/stdlib.h"
#include "sx126x.h"
#include "sx126x_hal.h"
#include "sx126x_hal_pico.h"
#include "sx126x_regs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PLR_SPI_SPEED_KHZ 500
#define PLR_SPI_SCK_PIN 2
#define PLR_SPI_TX_PIN 3
#define PLR_SPI_RX_PIN 4
#define PLR_SPI_CSN_PIN 5
#define PLR_RESET_PIN 6
#define PLR_BUSY_PIN 7

#define PLR_RF_FREQ_HZ 452000000 // 433MHz

// Image calibration values
// Band(MHz)    Freq1   Freq2
// 430 - 440    0x6B    0x6F
// 470 - 510    0x75    0x81
// 779 - 787    0xC1    0xC5

#define PLR_CALIB_FREQ1 0x6B
#define PLR_CALIB_FREQ2 0x6F

#define PREFIX_PAYLOAD '^'
#define PREFIX_DEBUG   '~'

#define RADIO_DEBUG(msg, ...) \
    printf("%c" msg "\n", PREFIX_DEBUG, ##__VA_ARGS__)

void radio_check_status(sx126x_status_t status, const char *msg) {
    if (status != SX126X_STATUS_OK) {
        RADIO_DEBUG("Error: %s failed with status %d\n", msg, status);
        exit(1);
    }
}

int main() {
    stdio_init_all();

    // Initialization
    sx126x_hal_pico_context_t radioCtx = {.spiInst = spi0,
                                          .speedKHz = PLR_SPI_SPEED_KHZ,
                                          .sckPin = PLR_SPI_SCK_PIN,
                                          .txPin = PLR_SPI_TX_PIN,
                                          .rxPin = PLR_SPI_RX_PIN,
                                          .csnPin = PLR_SPI_CSN_PIN,
                                          .rstPin = PLR_RESET_PIN,
                                          .busyPin = PLR_BUSY_PIN};

    if (!sx126x_hal_pico_init(&radioCtx)) {
        RADIO_DEBUG("Error initializing SX126x\n");
        return -1;
    }

    /* Initialization */
    // Reset Radio
    RADIO_DEBUG("Resetting radio...\n");
    radio_check_status(sx126x_reset(&radioCtx), "Reset");

    // Check status
    sx126x_chip_status_t chipStatus;
    radio_check_status(sx126x_get_status(&radioCtx, &chipStatus), "Get status");
    RADIO_DEBUG("Chip Status: CmdStatus=%d, ChipMode=%d\n", chipStatus.cmd_status, chipStatus.chip_mode);

    // Set to standby mode
    radio_check_status(sx126x_set_standby(&radioCtx, SX126X_STANDBY_CFG_RC), "Set Standby");

    // Configure DIO3 as TCXO control (Voltage: 1.7V, Timeout: 20ms)
    radio_check_status(sx126x_set_dio3_as_tcxo_ctrl(&radioCtx, SX126X_TCXO_CTRL_1_7V, 1280),
                       "Set TCXO");

    // Use DC-DC power unit
    radio_check_status(sx126x_set_reg_mode(&radioCtx, SX126X_REG_MODE_DCDC), "Set Regulator DCDC");
    /* Inizialitation End */

    /* --- Calibration --- */
    // Calibrate image For 433MHz
    radio_check_status(sx126x_cal_img(&radioCtx, PLR_CALIB_FREQ1, PLR_CALIB_FREQ2),
                       "Calibrate Image");

    // Configure DIO2 as RF Switch control
    radio_check_status(sx126x_set_dio2_as_rf_sw_ctrl(&radioCtx, true), "Set DIO2 as RF Switch");

    // Change to TXCO clock
    radio_check_status(sx126x_set_standby(&radioCtx, SX126X_STANDBY_CFG_XOSC), "Set Standby XOSC");

    // Remove transirory device errors
    sx126x_clear_device_errors(&radioCtx);

    // Calibrate image for 433MHz
    radio_check_status(sx126x_cal_img(&radioCtx, PLR_CALIB_FREQ1, PLR_CALIB_FREQ2),
                       "Calibrate Image");
    /* --- Calibration End --- */

    /* --- Error detection --- */
    sx126x_errors_mask_t device_errors;
    sx126x_get_device_errors(&radioCtx, &device_errors);
    RADIO_DEBUG("Device Errors: 0x%04X\n", device_errors);

    sx126x_get_status(&radioCtx, &chipStatus);
    RADIO_DEBUG("Chip Status after Init: CmdStatus=%d, ChipMode=%d\n", chipStatus.cmd_status,
           chipStatus.chip_mode);
    if (device_errors & SX126X_ERRORS_RC64K_CALIBRATION)
        RADIO_DEBUG("  - RC64K Calibration Failed\n");
    if (device_errors & SX126X_ERRORS_RC13M_CALIBRATION)
        RADIO_DEBUG("  - RC13M Calibration Failed\n");
    if (device_errors & SX126X_ERRORS_PLL_CALIBRATION)
        RADIO_DEBUG("  - PLL Calibration Failed\n");
    if (device_errors & SX126X_ERRORS_ADC_CALIBRATION)
        RADIO_DEBUG("  - ADC Calibration Failed\n");
    if (device_errors & SX126X_ERRORS_IMG_CALIBRATION)
        RADIO_DEBUG("  - Image Calibration Failed\n");
    if (device_errors & SX126X_ERRORS_XOSC_START)
        RADIO_DEBUG("  - XOSC Failed to Start\n");
    if (device_errors & SX126X_ERRORS_PLL_LOCK)
        RADIO_DEBUG("  - PLL Lock Failed\n");
    if (device_errors & SX126X_ERRORS_PA_RAMP)
        RADIO_DEBUG("  - PA Ramp Failed\n");
    /* --- Error detection End --- */

    // Set packet type
    radio_check_status(sx126x_set_pkt_type(&radioCtx, SX126X_PKT_TYPE_LORA), "Set Packet Type");

    sx126x_mod_params_lora_t modParams;
    modParams.sf = SX126X_LORA_SF10;
    modParams.bw = SX126X_LORA_BW_125;
    modParams.cr = SX126X_LORA_CR_4_5;
    modParams.ldro = 0;

    radio_check_status(sx126x_set_lora_mod_params(&radioCtx, &modParams), "Set Modulation Params");

    sx126x_pkt_params_lora_t pktParams;
    pktParams.preamble_len_in_symb = 12;
    pktParams.header_type = SX126X_LORA_PKT_EXPLICIT;
    pktParams.pld_len_in_bytes = 64;   // Max length for RX
    pktParams.crc_is_on = false;       // Don't enforce CRC check for now
    pktParams.invert_iq_is_on = false; // Listen for Downlink (Inverted IQ)
    radio_check_status(sx126x_set_lora_pkt_params(&radioCtx, &pktParams), "Set RX Packet Params");

    // Set IRQ for RX
    radio_check_status(
        sx126x_set_dio_irq_params(&radioCtx,
                                  SX126X_IRQ_RX_DONE | SX126X_IRQ_CRC_ERROR | SX126X_IRQ_TIMEOUT,
                                  SX126X_IRQ_RX_DONE | SX126X_IRQ_CRC_ERROR | SX126X_IRQ_TIMEOUT,
                                  SX126X_IRQ_NONE, SX126X_IRQ_NONE),
        "Set RX IRQ");

    // Set Sync Word back to Public (0x34)
    // Most Gateways use Public Network.
    radio_check_status(sx126x_set_lora_sync_word(&radioCtx, 0x34), "Set Sync Word (Public)");

    sx126x_get_device_errors(&radioCtx, &device_errors);
    if (device_errors != 0) {
        RADIO_DEBUG("WARNING: Device Errors before RX: 0x%04X\n", device_errors);
        sx126x_clear_device_errors(&radioCtx);
    }

    sx126x_set_rf_freq(&radioCtx, PLR_RF_FREQ_HZ);
    sx126x_set_rx(&radioCtx, 0);

    // Start RX
    // SX126X_RX_CONTINUOUS is 0xFFFFFF
    // Note: sx126x_set_rx takes timeout in ms.
    // If we pass 0xFFFFFF, it's a huge timeout (hours).
    // If we pass 0, it's Single mode without timeout (wait forever).
    // To be safe for continuous RX, we should use a large value or 0 if we restart manually.
    // Let's try 0 (Single mode, wait forever) and restart in loop.
    radio_check_status(sx126x_set_rx(&radioCtx, 0), "Set RX");

    // Stop Rx
    // sx126x_set_standby(&radioCtx, SX126X_STANDBY_CFG_RC);

    // Monitor RSSI
    int16_t rssi_inst = 0;
    sx126x_get_rssi_inst(&radioCtx, &rssi_inst);

    RADIO_DEBUG("[RX Monitor] RSSI INST: %d dBm\n", rssi_inst);

    int loop_cnt = 0;
    while (1) {
        uint16_t irq_status = 0;
        sx126x_get_irq_status(&radioCtx, &irq_status);

        if (irq_status & SX126X_IRQ_RX_DONE) {
            RADIO_DEBUG("Packet Received!\n");

            // Get payload length and pointer
            sx126x_rx_buffer_status_t rx_status;
            sx126x_get_rx_buffer_status(&radioCtx, &rx_status);
            RADIO_DEBUG("Length: %d, Start: %d\n", rx_status.pld_len_in_bytes,
                   rx_status.buffer_start_pointer);

            // Get RSSI/SNR
            sx126x_pkt_status_lora_t pkt_status;
            sx126x_get_lora_pkt_status(&radioCtx, &pkt_status);
            RADIO_DEBUG("[PKT_STATUS RSSI] RSSI: %d dBm, SNR: %d dB\n", pkt_status.rssi_pkt_in_dbm,
                   pkt_status.snr_pkt_in_db);

            uint8_t buffer[256];
            memset(buffer, 0, sizeof(buffer));
            if (rx_status.pld_len_in_bytes > 0) {
                sx126x_read_buffer(&radioCtx, rx_status.buffer_start_pointer, buffer, rx_status.pld_len_in_bytes);
                printf("%c", PREFIX_PAYLOAD);
                for (size_t i = 0; i < rx_status.pld_len_in_bytes; i++) {
                    printf("%02X", (unsigned char)buffer[i]);
                }
                printf("\n");
            } else {
                RADIO_DEBUG("Data: <Empty>\n");
            }

            sx126x_get_lora_pkt_status(&radioCtx, &pkt_status);

            // Clear IRQ
            sx126x_clear_irq_status(&radioCtx, SX126X_IRQ_ALL);

            // Restart Rx
            sx126x_set_rx(&radioCtx, 0);
        }
        else if (irq_status & SX126X_IRQ_CRC_ERROR) {
            RADIO_DEBUG("CRC Error!\n");
            sx126x_clear_irq_status(&radioCtx, SX126X_IRQ_ALL);
            sx126x_set_rx(&radioCtx, 0);
        }
        else if (irq_status & SX126X_IRQ_TIMEOUT) {
            sx126x_clear_irq_status(&radioCtx, SX126X_IRQ_ALL);
            sx126x_set_rx(&radioCtx, 0);
        }

        loop_cnt++;
        if (loop_cnt % 1000 == 0) {
            loop_cnt = 0;
            RADIO_DEBUG("[irq_status=0x%04X]\n", irq_status);
        }

        sleep_us(100 * 1000);
    }

    // Deinitialize
    sx126x_hal_pico_deinit(&radioCtx);

    return 0;
}
