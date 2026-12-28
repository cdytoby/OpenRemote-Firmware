#include "ui/battery_text.h"

#include <Arduino.h>

#include "power/battery_statistics.h"
#include "widgets/widget_settings.h"

String signedBatteryValue(float value, const char *suffix) {
  if (isnan(value)) return "Collecting data";
  char text[28];
  snprintf(text, sizeof(text), "%+.2f%%%s", value, suffix);
  return String(text);
}

const char *batteryEstimateLabel(const BatteryMetrics &metrics) {
  (void)metrics;
  return "Estimated until empty";
}

String batteryLearnedAverageText(const BatteryMetrics &metrics) {
  if (isnan(metrics.learnedDischargePerHour)) return "Collecting data";
  char text[32];
  snprintf(text, sizeof(text), "%.2f%% per hour", metrics.learnedDischargePerHour);
  return String(text);
}

String batteryEstimateText(const BatteryMetrics &metrics) {
  if (isnan(metrics.estimatedHours)) return "Collecting data";
  uint32_t totalMinutes = (uint32_t)roundf(metrics.estimatedHours * 60.0f);
  uint32_t hours = totalMinutes / 60U;
  uint32_t minutes = totalMinutes % 60U;
  char remaining[40];
  if (hours >= 24U) {
    uint32_t roundedHours = (totalMinutes + 30U) / 60U;
    uint32_t days = roundedHours / 24U;
    uint32_t remainingHours = roundedHours % 24U;
    snprintf(remaining, sizeof(remaining), "%lu day%s %lu hour%s",
             (unsigned long)days, days == 1U ? "" : "s",
             (unsigned long)remainingHours, remainingHours == 1U ? "" : "s");
    return String(remaining);
  }
  snprintf(remaining, sizeof(remaining), "%luh %lumin",
           (unsigned long)hours, (unsigned long)minutes);
  return String(remaining);
}

/*
  A duration since a past event, in full words for the Battery information
  page ("6 hours", "2 days 3 hours") - distinct from batteryEstimateText()
  above, which is a REMAINING time with its own "Estimated" framing and never
  needs to say "Just now" or a bare minute count.
*/
static String formatElapsedWords(float hours) {
  if (isnan(hours) || hours < 0.0f) return "Not yet known";
  uint32_t totalMinutes = (uint32_t)roundf(hours * 60.0f);
  if (totalMinutes < 1U) return "Just now";
  char text[40];
  if (totalMinutes < 60U) {
    snprintf(text, sizeof(text), "%lu minute%s", (unsigned long)totalMinutes,
             totalMinutes == 1U ? "" : "s");
    return String(text);
  }
  uint32_t roundedHours = (totalMinutes + 30U) / 60U;
  if (roundedHours < 24U) {
    snprintf(text, sizeof(text), "%lu hour%s", (unsigned long)roundedHours,
             roundedHours == 1U ? "" : "s");
    return String(text);
  }
  uint32_t days = roundedHours / 24U;
  uint32_t remainingHours = roundedHours % 24U;
  if (remainingHours) {
    snprintf(text, sizeof(text), "%lu day%s %lu hour%s",
             (unsigned long)days, days == 1U ? "" : "s",
             (unsigned long)remainingHours, remainingHours == 1U ? "" : "s");
  } else {
    snprintf(text, sizeof(text), "%lu day%s", (unsigned long)days, days == 1U ? "" : "s");
  }
  return String(text);
}

/*
  The same duration compacted for a widget's headline number, which has no
  room for "2 days 3 hours": "5 min", "6h", "2d 3h". Hours are dropped once
  there is at least an hour to show - a widget's number is read at a glance,
  not studied.
*/
static String formatElapsedCompact(float hours) {
  if (isnan(hours) || hours < 0.0f) return "--";
  uint32_t totalMinutes = (uint32_t)roundf(hours * 60.0f);
  char text[16];
  if (totalMinutes < 60U) {
    // "22 min", the spelling WebConfig's own preview uses for this case.
    snprintf(text, sizeof(text), "%lu min", (unsigned long)totalMinutes);
    return String(text);
  }
  if (totalMinutes < 24U * 60U) {
    // Two units, not one: a bare "15h" threw away the 22 minutes the Battery
    // page was showing at the same moment, which read as the widget being
    // wrong rather than shorter.
    snprintf(text, sizeof(text), "%luh %lum", (unsigned long)(totalMinutes / 60U),
             (unsigned long)(totalMinutes % 60U));
    return String(text);
  }
  // Past a day, hours are the useful second unit and minutes are noise.
  uint32_t roundedHours = (totalMinutes + 30U) / 60U;
  uint32_t days = roundedHours / 24U;
  uint32_t remainingHours = roundedHours % 24U;
  snprintf(text, sizeof(text), "%lud %luh", (unsigned long)days, (unsigned long)remainingHours);
  return String(text);
}

String batterySinceFullText(const BatteryMetrics &metrics) {
  if (!metrics.sinceFullKnown) return "0 minutes";
  return formatElapsedWords(metrics.sinceFullHours);
}

/*
  Formats one statistic from the Battery information page for display on a
  battery widget or a custom widget's battery element, when a single
  statistic has been chosen in place of the usual percentage. valueOut is the
  big number a widget shows; labelOut names it, because a bare "6h" or "+0.4%"
  means nothing without the label beside it that the settings page gives it
  for free.
*/
void formatBatteryWidgetStatistic(uint8_t stat, char *valueOut, size_t valueSize,
                                  char *labelOut, size_t labelSize) {
  BatteryMetrics metrics = currentBatteryMetrics();
  switch (stat) {
    case BATTERY_STAT_LEVEL:
      if (metrics.percent < 0.0f) strlcpy(valueOut, "--", valueSize);
      else snprintf(valueOut, valueSize, "%.1f%%", metrics.percent);
      strlcpy(labelOut, "Battery level", labelSize);
      break;
    case BATTERY_STAT_VOLTAGE:
      snprintf(valueOut, valueSize, metrics.voltage >= 0.0f ? "%.2fV" : "--", metrics.voltage);
      strlcpy(labelOut, "Voltage", labelSize);
      break;
    case BATTERY_STAT_RATE:
      if (isnan(metrics.ratePerHour)) strlcpy(valueOut, "--", valueSize);
      else snprintf(valueOut, valueSize, "%+.1f%%/h", metrics.ratePerHour);
      strlcpy(labelOut, "Rate", labelSize);
      break;
    case BATTERY_STAT_CHANGE_1H:
      if (isnan(metrics.change1h)) strlcpy(valueOut, "--", valueSize);
      else snprintf(valueOut, valueSize, "%+.1f%%", metrics.change1h);
      strlcpy(labelOut, "Last hour", labelSize);
      break;
    case BATTERY_STAT_CHANGE_24H:
      if (isnan(metrics.change24h)) strlcpy(valueOut, "--", valueSize);
      else snprintf(valueOut, valueSize, "%+.1f%%", metrics.change24h);
      strlcpy(labelOut, "Last 24 hours", labelSize);
      break;
    case BATTERY_STAT_SINCE_FULL:
      strlcpy(valueOut, metrics.sinceFullKnown
        ? formatElapsedCompact(metrics.sinceFullHours).c_str() : "0 min", valueSize);
      strlcpy(labelOut, "Since full charge", labelSize);
      break;
    case BATTERY_STAT_ESTIMATE:
      // The Battery page's own wording is written for a full-width row:
      // "2 days 5 hours", or "Collecting data" before there is an estimate.
      // Neither fits a widget's headline, so this compacts it the way the
      // since-full statistic above already is ("2d 5h"), and falls back to
      // the same "--" every other statistic here uses for "not known yet".
      strlcpy(valueOut, formatElapsedCompact(metrics.estimatedHours).c_str(), valueSize);
      strlcpy(labelOut, "Until empty", labelSize);
      break;
    default:
      valueOut[0] = '\0';
      labelOut[0] = '\0';
      break;
  }
}
