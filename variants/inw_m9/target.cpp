#include <Arduino.h>
#include "target.h"
#include <new>

InwM9Board board;

// One SPI host for the radio, the SD card and the panel (bus_shared), on the same
// pins, as on the T-Deck and the pager.
SPIClass inw_spi(FSPI);

// The M9's radio is an LR1110. Shared code (the spectrum, the radio watchdog, the USB
// radio commands) names an SX1262 called "radio" and checks radio_chip before it
// touches it, so that object is kept for them to compile against and never begun.
// The mesh runs on radio_lr. The RF switch, TCXO and begin() are MeshCore's own M9
// variant (variants/thinknode_m9/target.cpp, MIT), which runs on real M9s.
RADIO_CLASS radio = new Module(P_LORA_NSS, P_LORA_DIO_1, P_LORA_RESET, P_LORA_BUSY, inw_spi);
CustomLR1110 radio_lr = new Module(P_LORA_NSS, P_LORA_DIO_1, P_LORA_RESET, P_LORA_BUSY, inw_spi);

// radio_driver has to stay a plain object (MeshCore's MyMesh.cpp and ESP32Board.cpp use
// it that way): built into this storage once the radio has started.
alignas(CustomLR1110Wrapper) static uint8_t s_driver_store[sizeof(CustomLR1110Wrapper)];
RadioLibWrapper& radio_driver = *reinterpret_cast<RadioLibWrapper*>(s_driver_store);
const char* radio_chip = "none";

InwRTCClock rtc_clock;
InwSensors sensors;

bool radio_init() {
  if (radio_chip[0] != 'n') return true;   // built once; never placement-new over a live driver
  rtc_clock.begin();
  inw_spi.begin(P_LORA_SCLK, P_LORA_MISO, P_LORA_MOSI, P_LORA_NSS);
#ifdef LORA_CR
  const uint8_t cr = LORA_CR;
#else
  const uint8_t cr = 5;
#endif
  const int state = radio_lr.begin(LORA_FREQ, LORA_BW, LORA_SF, cr, RADIOLIB_LR11X0_LORA_SYNC_WORD_PRIVATE,
                                   LORA_TX_POWER, 16, 3.3f);   // 3.3 V TCXO, as MeshCore's and Meshtastic's M9 builds
  if (state != RADIOLIB_ERR_NONE) {
    Serial.printf("[radio] LR1110 did not start (%d)\n", state);
    return false;
  }
  // RF switch on DIO5/DIO6, MeshCore's M9 table. A wrong one costs transmit power
  // with no error, so it is copied, not worked out.
  static const uint32_t rfswitch_dios[] = {
    RADIOLIB_LR11X0_DIO5, RADIOLIB_LR11X0_DIO6, RADIOLIB_NC, RADIOLIB_NC, RADIOLIB_NC,
  };
  static const Module::RfSwitchMode_t rfswitch_table[] = {
    { LR11x0::MODE_STBY,  { LOW,  LOW  } },
    { LR11x0::MODE_RX,    { HIGH, LOW  } },
    { LR11x0::MODE_TX,    { HIGH, HIGH } },
    { LR11x0::MODE_TX_HP, { LOW,  HIGH } },
    { LR11x0::MODE_TX_HF, { LOW,  LOW  } },
    { LR11x0::MODE_GNSS,  { LOW,  LOW  } },
    { LR11x0::MODE_WIFI,  { LOW,  LOW  } },
    END_OF_MODE_TABLE,
  };
  radio_lr.setRfSwitchTable(rfswitch_dios, rfswitch_table);
  // CRC on, as on every MeshCore node (for LoRa the length only means on or off).
  radio_lr.setCRC(1);
  radio_lr.explicitHeader();
  uint8_t hw = 0, dev = 0, maj = 0, min = 0;
  if (radio_lr.getVersion(&hw, &dev, &maj, &min) == RADIOLIB_ERR_NONE)
    Serial.printf("[radio] LR1110 hw %02X dev %02X firmware %u.%u\n", hw, dev, maj, min);
  new (s_driver_store) CustomLR1110Wrapper(radio_lr, board);
  radio_chip = "LR1110";
  return true;
}

mesh::LocalIdentity radio_new_identity() {
  RadioNoiseListener rng(radio_lr);
  return mesh::LocalIdentity(&rng);
}
