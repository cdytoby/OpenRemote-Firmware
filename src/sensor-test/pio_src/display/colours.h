#pragma once

#include <Arduino.h>

// ---------------------------------------------------------------------------
// Basic RGB565 colours
// ---------------------------------------------------------------------------

static const uint16_t C_BLACK   = 0x0000;
static const uint16_t C_RED     = 0xF800;
static const uint16_t C_GREEN   = 0x07E0;
static const uint16_t C_CYAN    = 0x07FF;
static const uint16_t C_YELLOW  = 0xFFE0;
static const uint16_t C_WHITE   = 0xFFFF;
static const uint16_t C_ORANGE  = 0xFD20;

static const uint16_t C_HEADER  = 0x0208;   // title bar fill
static const uint16_t C_PANEL   = 0x18E3;   // panel fill, slightly above black
static const uint16_t C_OUTLINE = 0x39E7;   // panel borders and centre lines
static const uint16_t C_LABEL   = 0x8C71;   // dim grey label text
