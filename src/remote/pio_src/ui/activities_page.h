#pragma once

#include <Arduino.h>
#include <lvgl.h>

/*
  Widgets placed on the Activities landing page.

  That page has no Tile array - it draws itself from the activity list - so a
  widget on it needs somewhere of its own to live, the same way a device page
  needed DeviceWidget.
*/
struct ActivitiesWidget {
  uint8_t kind;
  uint8_t row;      // top row it occupies; a large widget covers the next too
  uint8_t custom;
  bool slim;
  bool autoHide;
};

static const uint8_t MAX_ACTIVITIES_WIDGETS = 6;

extern char activitiesThemePath[72];
extern ActivitiesWidget activitiesWidgets[MAX_ACTIVITIES_WIDGETS];
extern uint8_t activitiesWidgetCount;

void activityCardEvent(lv_event_t *e);
uint8_t activityCardIconPixels();
int activityCardPixels(uint8_t iconSize);
void renderActivitiesPage();
void finaliseActivitiesPageScrolling();
