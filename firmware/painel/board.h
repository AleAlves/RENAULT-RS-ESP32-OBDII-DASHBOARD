#pragma once
// ESP32-2432S028R: tela de 2,8" 320 x 240 (SPI) e toque resistivo XPT2046 (outro SPI).
// A versão capacitiva (S028C) usa outro controlador de toque e ainda não está configurada.
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "config.h"

class Board : public lgfx::LGFX_Device {
#if PANEL_ST7789
  lgfx::Panel_ST7789 panel;
#else
  lgfx::Panel_ILI9341 panel;
#endif
  lgfx::Bus_SPI bus;
  lgfx::Light_PWM light;
  lgfx::Touch_XPT2046 touch;

public:
  Board() {
    {
      auto c = bus.config();
      c.spi_host = HSPI_HOST;
      c.freq_write = 40000000;
      c.freq_read = 16000000;
      c.pin_sclk = 14;
      c.pin_mosi = 13;
      c.pin_miso = 12;
      c.pin_dc = 2;
      bus.config(c);
      panel.setBus(&bus);
    }
    {
      auto c = panel.config();
      c.pin_cs = 15;
      c.pin_rst = -1; // ligado ao reset da própria placa
      c.panel_width = 240;
      c.panel_height = 320;
      c.invert = INVERT_COLORS;
      panel.config(c);
    }
    {
      auto c = light.config();
      c.pin_bl = 21;
      c.pwm_channel = 7;
      light.config(c);
      panel.setLight(&light);
    }
    {
      auto c = touch.config();
      c.x_min = 300;
      c.x_max = 3900;
      c.y_min = 300;
      c.y_max = 3900;
      c.pin_int = 36;
      c.bus_shared = false;
      c.spi_host = VSPI_HOST;
      c.freq = 1000000;
      c.pin_sclk = 25;
      c.pin_mosi = 32;
      c.pin_miso = 39;
      c.pin_cs = 33;
      touch.config(c);
      panel.setTouch(&touch);
    }
    setPanel(&panel);
  }
};
