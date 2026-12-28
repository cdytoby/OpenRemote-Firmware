#include "ui/page_layout.h"

#include <Arduino.h>
#include <lvgl.h>

#include "model/runtime_theme.h"
#include "settings/user_settings.h"
#include "ui/page_ui.h"

// Highest row index actually populated on the remote page being built, +1.
// Reset by renderActivityPage()/renderDevicePage(), raised by each tile.
// finaliseRemotePageScrolling() needs it to pick the right calibration entry.
uint8_t remotePageRowCount = 0;

void notePopulatedRemoteRow(uint8_t row) {
  if ((int)row + 1 > (int)remotePageRowCount) remotePageRowCount = row + 1;
}

// Y of the first control row inside `content`, from the active theme's split.
//
// 42 is the canonical 5-row split, so this reads as "how far below the
// tightest possible layout does this theme's split sit", plus a 4px margin.
// The floor used to be 5, which quietly swallowed most of the Row 5 debug
// calibration: that row's split is 42, the dropdown offers +/-10, and every
// value from 32 to 43 came back as exactly 5. Twelve of twenty-one settings
// did nothing, which is why adjusting the 5-row split appeared to be ignored
// while 1-4 rows responded normally. A floor of 0 is safe because `content`
// already starts below the top bar, so y=0 is the top of the usable area.
int themeGridStartY() {
  if (!activeRuntimeThemeStyle) return 5;
  return max(0, (int)activeRuntimeThemeStyle->split - 42 + 4);
}

// Decide whether a page can scroll at all, after its tiles have been placed.
//
// The bottom pad is zero on purpose. Both remote pages used to set 12px for
// breathing room at the end of a scroll, but LVGL counts that pad toward the
// scrollable extent, so it bought 12px of travel *past* the point where the
// last row is flush with the bottom of the content area - and that surplus
// comes straight off the top, dragging the first row up under the title bar.
// On a 4-row theme (split 93, grid starts at 55) carrying a fifth row of
// buttons, the last tile ends at y=307 in a 258px area: 49px of real
// overflow, but 61px of allowed scroll, so the first row was clipped by 6px
// at the end of the drag. With no pad, travel stops exactly when the content
// is fully revealed.
//
// This does not stop a genuinely taller page from scrolling further. First-row
// headroom at full scroll is 214 - (rows - 1) * 52, so five rows keep 6px in
// hand while six rows are -46px and must clip - which is correct, because six
// rows cannot fit however the split is set.
void finaliseRemotePageScrolling() {
  lv_obj_set_style_pad_bottom(content, 0, 0);
  lv_obj_update_layout(content);
  int overflow = lv_obj_get_scroll_bottom(content);
  if (overflow <= 0) {
    lv_obj_clear_flag(content, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_OFF);
    lv_obj_scroll_to_y(content, 0, LV_ANIM_OFF);
    return;
  }
  // Stopping flush leaves the grid wherever the arithmetic happens to land -
  // 44 for five rows on a 4-row theme, when five rows are calibrated to sit at
  // debugRowPixels[4]. Scrolling is allowed to continue until the grid reaches
  // the calibrated position for the number of rows actually on this page, so a
  // page scrolled to show N rows ends up exactly where a native N-row theme
  // would have put them. The extra travel is bought with bottom padding, which
  // is the only thing LVGL counts beyond the children's own extent.
  //
  // Only ever *adds* travel: if the content needs more scroll than the
  // calibrated position (six rows land at S -8, past every entry) the padding
  // is zero and the page scrolls as far as its content demands. Row counts
  // above 5 have no calibration entry and always fall back to flush.
  if (remotePageRowCount < 1 || remotePageRowCount > 5) return;
  int splitAtFullScroll =
    lv_obj_get_y(content) + themeGridStartY() - overflow - 4;
  int calibrated = (int)debugRowPixels[remotePageRowCount - 1];
  if (splitAtFullScroll > calibrated) {
    lv_obj_set_style_pad_bottom(content, splitAtFullScroll - calibrated, 0);
  }
}
