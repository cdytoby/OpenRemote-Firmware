#pragma once

#include <Arduino.h>
#include <LovyanGFX.hpp>

#include "display/lcd_panel.h"
#include "hardware/pins.h"

class OpenRemoteDisplay : public lgfx::LGFX_Device {
 private:
  lgfx::Panel_ILI9341 panel;
  // The ST7789 panels (BuyDisplay's 2.8" ST7789V and similar) were until now
  // driven by the ILI9341 driver above, which works only because the two
  // controllers share most MIPI DCS commands - and only under Arduino_GFX,
  // whose init sequence is loose enough to be tolerated. LovyanGFX's ILI9341
  // init is stricter and those panels would not come up on it at all, which
  // is why anyone fitting one had to give up LovyanGFX and its frame rate.
  // Both panels derive from Panel_LCD, so the same parallel bus drives either.
  lgfx::Panel_ST7789 panelSt7789;
  lgfx::Bus_Parallel8 bus;

 public:
  OpenRemoteDisplay() {
    auto busConfig = bus.config();
    // 20MHz, not 40. This is the value the bus carries before any saved
    // preference is applied, so it is what an unconfigured or mid-boot panel
    // sees - and a display that comes up readable and slow is a better failure
    // than one showing bands of noise. setBusFrequency() raises it afterwards
    // for panels that have asked for more.
    busConfig.freq_write = 20000000;
    busConfig.pin_wr = PIN_LCD_WR;
    busConfig.pin_rd = PIN_LCD_RD;
    busConfig.pin_rs = PIN_LCD_DC;
    busConfig.pin_d0 = PIN_LCD_D0;
    busConfig.pin_d1 = PIN_LCD_D1;
    busConfig.pin_d2 = PIN_LCD_D2;
    busConfig.pin_d3 = PIN_LCD_D3;
    busConfig.pin_d4 = PIN_LCD_D4;
    busConfig.pin_d5 = PIN_LCD_D5;
    busConfig.pin_d6 = PIN_LCD_D6;
    busConfig.pin_d7 = PIN_LCD_D7;
    bus.config(busConfig);
    panel.setBus(&bus);

    auto panelConfig = panel.config();
    panelConfig.pin_cs = PIN_LCD_CS;
    panelConfig.pin_rst = PIN_LCD_RST;
    panelConfig.pin_busy = -1;
    panelConfig.memory_width = LCD_W;
    panelConfig.memory_height = LCD_H;
    panelConfig.panel_width = LCD_W;
    panelConfig.panel_height = LCD_H;
    panelConfig.offset_rotation = 2;
    panel.config(panelConfig);
    setPanel(&panel);

    // The ST7789 alternative, configured now and selected at boot by
    // selectPanel() once the saved module choice has been read.
    panelSt7789.setBus(&bus);
    auto st7789Config = panelSt7789.config();
    st7789Config.pin_cs = PIN_LCD_CS;
    st7789Config.pin_rst = PIN_LCD_RST;
    st7789Config.pin_busy = -1;
    st7789Config.memory_width = LCD_W;
    st7789Config.memory_height = LCD_H;
    st7789Config.panel_width = LCD_W;
    st7789Config.panel_height = LCD_H;
    st7789Config.offset_x = 0;
    st7789Config.offset_y = 0;
    // Zero, not the 2 the ILI9341 above uses. That difference is a property of
    // the controller rather than of this board: upstream OMOTE also uses 2 for
    // its ILI9341, and the working ST7789 port of that same Rev 5 hardware
    // changes precisely this field to 0. Copying the ILI9341's 2 here would
    // land the image rotated.
    st7789Config.offset_rotation = 0;
    st7789Config.dummy_read_pixel = 8;
    st7789Config.dummy_read_bits = 1;
    // These panels are wired write-only on this board, so nothing reads back.
    st7789Config.readable = false;
    // Left off deliberately. The old BuyDisplay module option forced inversion
    // ON to cancel out the wrong driver's colours; with a real ST7789 driver
    // the panel is already the right way round, and inversion is now a switch
    // the user owns rather than something a dropdown sets behind their back.
    st7789Config.invert = false;
    st7789Config.rgb_order = false;
    st7789Config.dlen_16bit = false;
    st7789Config.bus_shared = false;
    panelSt7789.config(st7789Config);
  }

  // Called from setup() after Preferences has been read and BEFORE init(),
  // because LovyanGFX binds the panel when the bus starts.
  void selectPanel(uint8_t moduleChoice) {
    setPanel(moduleChoice == DISPLAY_MODULE_ST7789
               ? static_cast<lgfx::Panel_Device *>(&panelSt7789)
               : static_cast<lgfx::Panel_Device *>(&panel));
  }

  // Called from setup() after Preferences has been read, before init(), so
  // the stored LCD write-clock choice can be applied before the bus starts.
  void setBusFrequency(uint32_t hz) {
    auto busConfig = bus.config();
    busConfig.freq_write = hz;
    bus.config(busConfig);
  }

};
