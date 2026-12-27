#pragma once

#include <Arduino.h>
#include <lvgl.h>

/*
  The page dots.

  One bar for the whole page strip, on uiRoot above the tiles, so it stays
  still while the pages slide beneath it. Each tile used to carry its own
  dots, which slid away with the page. The white dot is not recoloured when a
  swipe lands: it follows the strip's scroll position on every scroll event,
  so it glides from one dot to the next with the finger and settles on the new
  page. In both menu styles the bar is a small dark pill that keeps the dots
  readable over full-height content, such as the Settings home list.
*/
static const int PAGE_DOT_PITCH = 16;
static const int PAGE_DOT_INSET = 5;

extern lv_obj_t *pageDotsBar;
extern lv_obj_t *pageDotsActive;

void positionPageDotsActive();
void drawDots();
