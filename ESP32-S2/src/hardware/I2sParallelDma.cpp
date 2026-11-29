/**
 * @file I2sParallelDma.cpp
 * @brief I2S LCD parallel DMA driver for the LED matrix.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "hardware/I2sParallelDma.h"

#include <Arduino.h>
#include <driver/gpio.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_rom_gpio.h>
#include <rom/lldesc.h>
#include <soc/dport_reg.h>
#include <soc/gpio_sig_map.h>
#include <soc/i2s_reg.h>
#include <soc/i2s_struct.h>
#include <soc/system_reg.h>

#if __has_include(<esp_private/periph_ctrl.h>)
#include <esp_private/periph_ctrl.h>
#else
#include <driver/periph_ctrl.h>
#endif

namespace hardware {

    namespace {
        constexpr const char *TAG = "I2sDma";
        constexpr size_t MAX_DESCRIPTOR_BYTES = 4092;
        constexpr uint32_t I2S_SOURCE_HZ = 160000000;
        constexpr uint32_t CLOCK_DIVIDER = 4;

        void configurePin(int pin, int signal) {
            if (pin < 0) {
                return;
            }
            esp_rom_gpio_pad_select_gpio(pin);
            gpio_set_direction(static_cast<gpio_num_t>(pin), GPIO_MODE_OUTPUT);
            gpio_set_drive_capability(static_cast<gpio_num_t>(pin), GPIO_DRIVE_CAP_3);
            esp_rom_gpio_connect_out_signal(pin, signal, false, false);
        }
    } // namespace

    bool I2sParallelDma::begin(const Config &config, uint16_t *data, size_t words) {
        buffer = data;
        wordCount = words;

        DPORT_SET_PERI_REG_MASK(DPORT_PERIP_RST_EN0_REG, DPORT_I2S0_RST);
        DPORT_CLEAR_PERI_REG_MASK(DPORT_PERIP_RST_EN0_REG, DPORT_I2S0_RST);
        DPORT_SET_PERI_REG_MASK(DPORT_PERIP_CLK_EN_REG, DPORT_I2S0_CLK_EN);

        configurePin(config.clockPin, I2S0O_WS_OUT_IDX);
        for (size_t i = 0; i < 8; i++) {
            configurePin(config.dataPins[i], I2S0O_DATA_OUT8_IDX + static_cast<int>(i));
        }

        auto *dev = &I2S0;

        dev->sample_rate_conf.val = 0;
        dev->sample_rate_conf.rx_bits_mod = 16;
        dev->sample_rate_conf.tx_bits_mod = 16;
        dev->sample_rate_conf.rx_bck_div_num = 2;
        dev->sample_rate_conf.tx_bck_div_num = 2;

        const uint32_t divider = I2S_SOURCE_HZ / (CLOCK_DIVIDER * config.clockHz);
        dev->clkm_conf.clk_sel = 2;
        dev->clkm_conf.clkm_div_a = 1;
        dev->clkm_conf.clkm_div_b = 0;
        dev->clkm_conf.clkm_div_num = divider;
        dev->clkm_conf.clk_en = 1;

        dev->conf2.val = 0;
        dev->conf2.lcd_en = 1;
        dev->conf2.lcd_tx_wrx2_en = 0;
        dev->conf2.lcd_tx_sdx2_en = 0;

        dev->conf.val = 0;
        dev->conf.tx_dma_equal = 1;
        dev->conf.pre_req_en = 1;

        dev->fifo_conf.val = 0;
        dev->fifo_conf.rx_data_num = 32;
        dev->fifo_conf.tx_data_num = 32;
        dev->fifo_conf.dscr_en = 1;
        dev->fifo_conf.tx_fifo_mod = 1;
        dev->fifo_conf.rx_fifo_mod_force_en = 1;
        dev->fifo_conf.tx_fifo_mod_force_en = 1;

        dev->conf_chan.val = 0;
        dev->conf_chan.tx_chan_mod = 1;
        dev->conf_chan.rx_chan_mod = 1;

        dev->conf.rx_fifo_reset = 1;
        while (dev->conf.rx_fifo_reset_st) {
        }
        dev->conf.rx_fifo_reset = 0;
        dev->conf.tx_fifo_reset = 1;
        while (dev->conf.tx_fifo_reset_st) {
        }
        dev->conf.tx_fifo_reset = 0;

        dev->lc_conf.in_rst = 1;
        dev->lc_conf.in_rst = 0;
        dev->lc_conf.out_rst = 1;
        dev->lc_conf.out_rst = 0;
        dev->lc_conf.ahbm_rst = 1;
        dev->lc_conf.ahbm_rst = 0;

        dev->in_link.val = 0;
        dev->out_link.val = 0;

        dev->conf.rx_reset = 1;
        dev->conf.tx_reset = 1;
        dev->conf.rx_reset = 0;
        dev->conf.tx_reset = 0;

        dev->conf1.val = 0;
        dev->conf1.tx_stop_en = 0;
        dev->timing.val = 0;

        const size_t bytes = wordCount * sizeof(uint16_t);
        descriptorCount = (bytes + MAX_DESCRIPTOR_BYTES - 1) / MAX_DESCRIPTOR_BYTES;
        descriptors = heap_caps_malloc(sizeof(lldesc_t) * descriptorCount, MALLOC_CAP_DMA);
        if (descriptors == nullptr) {
            ESP_LOGE(TAG, "DMA descriptor allocation failed");
            return false;
        }

        auto *links = static_cast<lldesc_t *>(descriptors);
        const size_t wordsPerDescriptor = MAX_DESCRIPTOR_BYTES / sizeof(uint16_t);
        for (size_t i = 0; i < descriptorCount; i++) {
            const size_t offset = i * wordsPerDescriptor;
            const size_t chunkWords = (i == descriptorCount - 1) ? wordCount - offset : wordsPerDescriptor;
            const size_t chunkBytes = chunkWords * sizeof(uint16_t);
            lldesc_t *link = &links[i];
            link->size = chunkBytes;
            link->length = chunkBytes;
            link->buf = reinterpret_cast<uint8_t *>(&data[offset]);
            link->eof = (i == descriptorCount - 1) ? 1 : 0;
            link->sosf = 0;
            link->owner = 1;
            link->qe.stqe_next = &links[(i + 1) % descriptorCount];
            link->offset = 0;
        }

        ESP_LOGI(TAG, "I2S LCD DMA ready: %u words, %u descriptors", wordCount, descriptorCount);
        return true;
    }

    void I2sParallelDma::start() {
        auto *dev = &I2S0;
        dev->lc_conf.val = I2S_OUT_DATA_BURST_EN | I2S_OUTDSCR_BURST_EN;
        dev->out_link.addr = reinterpret_cast<uint32_t>(descriptors);
        dev->out_link.stop = 0;
        dev->out_link.start = 1;
        dev->conf.tx_start = 1;
    }

    void I2sParallelDma::stop() {
        auto *dev = &I2S0;
        dev->out_link.stop = 1;
        dev->out_link.start = 0;
        dev->conf.tx_start = 0;
    }

    void I2sParallelDma::dumpStatus() const {
        auto *dev = &I2S0;
        Serial.printf("i2s out_link=0x%08x dscr=0x%08x next=0x%08x buf=0x%08x\r\n",
                      static_cast<unsigned>(dev->out_link.val),
                      static_cast<unsigned>(dev->out_link_dscr),
                      static_cast<unsigned>(dev->out_link_dscr_bf0),
                      static_cast<unsigned>(dev->out_link_dscr_bf1));
        Serial.printf("i2s tx_start=%u lc_state0=0x%08x lc_conf=0x%08x\r\n",
                      static_cast<unsigned>(dev->conf.tx_start),
                      static_cast<unsigned>(dev->lc_state0.val),
                      static_cast<unsigned>(dev->lc_conf.val));
    }

} // namespace hardware
