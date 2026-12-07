// ThinkNode M9 display: ST7789, 240x320, on the shared SPI bus (radio, SD).
// Brightness is left to backlight.h (PWM on PIN_TFT_BL, lit when LOW).
//
// Rotation 3, landscape: what Meshtastic's M9 build gives LovyanGFX. If a first
// run shows the picture upside down, Settings > Display turns it over.

#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "board_pins.h"

#define TFT_ROTATION 3

class LGFX : public lgfx::LGFX_Device {
    lgfx::Panel_ST7789 _panel;
    lgfx::Bus_SPI      _bus;

public:
    LGFX() {
        { // shared SPI bus
            auto c = _bus.config();
            c.spi_host    = SPI2_HOST;   // one host for the bus, as on the T-Deck (Meshtastic gives the panel SPI3)
            c.spi_mode    = 0;
            c.freq_write  = 40000000;   // the ST7789's safe speed; the T-Deck runs 80, to try here once it works
            c.freq_read   = 16000000;
            // No DMA on this board. On the owner's M9 everything sent by DMA (screen changes, the
            // icons redrawn on their own) arrived with each pixel's two bytes swapped: the dark
            // green theme came out brown and pink, its gold purple. Still frames, sent by the CPU,
            // were right. Without a DMA channel every send takes that CPU path; a frame still
            // takes the same ~31 ms at 40 MHz, the CPU is just busy for it.
            c.dma_channel = 0;
            c.pin_sclk    = PIN_SPI_SCK;
            c.pin_mosi    = PIN_SPI_MOSI;
            c.pin_miso    = PIN_SPI_MISO;
            c.pin_dc      = PIN_TFT_DC;
            _bus.config(c);
            _panel.setBus(&_bus);
        }
        { // ST7789 panel
            auto c = _panel.config();
            c.pin_cs          = PIN_TFT_CS;
            c.pin_rst         = PIN_TFT_RST;
            c.pin_busy        = -1;
            c.memory_width    = 240;
            c.memory_height   = 320;
            c.panel_width     = 240;
            c.panel_height    = 320;
            c.offset_x        = 0;
            c.offset_y        = 0;
            c.offset_rotation = 0;
            c.readable        = true;
            c.invert          = true;   // IPS: Adafruit's ST7789 init turns inversion on too
            c.rgb_order       = false;
            c.bus_shared      = true;   // LoRa + SD share this bus
            _panel.config(c);
        }
        setPanel(&_panel);
    }
    // The speed pictures are sent at, changed on the spot (it takes effect with the next thing drawn).
    void writeFreq(uint32_t hz) { auto c = _bus.config(); c.freq_write = hz; _bus.config(c); }
    uint32_t writeFreq() const { return _bus.config().freq_write; }
};
