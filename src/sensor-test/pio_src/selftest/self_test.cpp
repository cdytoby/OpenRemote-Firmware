#include "selftest/self_test.h"

#include <Arduino.h>

#include "display/lcd.h"
#include "selftest/lcd_bus_test.h"
#include "selftest/lcd_power_test.h"
#include "selftest/microphone_test.h"
#include "selftest/screen_failures.h"
#include "selftest/sd_card_test.h"

// ---------------------------------------------------------------------------
// Rev 6 power-on self-test
//
// Every result below is measured, never assumed. The LCD bus test reads each
// pin back through the ESP32's own input buffer, so a pin that is shorted to a
// rail or bridged to its neighbour is caught even though the firmware "wrote"
// the right value - which is exactly the failure that produces a white screen
// while the driver still reports success.
//
// Pin numbers were verified against the Rev 6 KiCad netlist
// (PCB/Revision 6/OpenRemote.kicad_pcb), not copied from the Rev 5 demo.
// ---------------------------------------------------------------------------

static void printScreenVerdict(const ScreenFailures &failures) {
  if (failures.any()) {
    Serial.println("  *** SCREEN FAIL ***");
    Serial.printf("  Failed: %s\n", failures.text());
    Serial.println("  A failing pin above is why the panel shows white: the");
    Serial.println("  driver still reports success because it cannot see the");
    Serial.println("  bus. Probe that pin at its J2 pad and at the ESP32.");
  } else {
    Serial.println("  SCREEN PASS - all 12 bus pins drive and read back cleanly,");
    Serial.println("  no shorts between them, both power controls respond.");
    Serial.println("  If the panel is still white the fault is past the pins:");
    Serial.println("  the J2 connector joints, the flex seating, or the panel.");
  }
}

// Runs every check and prints one unambiguous verdict per subsystem.
void runSelfTest() {
  Serial.println();
  Serial.println("===========================================================");
  Serial.println("  OpenRemote Rev 6 hardware self-test");
  Serial.println("===========================================================");

  ScreenFailures screenFailures;
  testLcdLevels(screenFailures);
  testLcdShorts(screenFailures);
  testLcdPowerPins(screenFailures);
  restoreLcdBus();
  lcdPowerOn();
  bool sdPassed = testSdCard();
  bool microphonePassed = testMicrophone();

  Serial.println();
  Serial.println("-----------------------------------------------------------");
  Serial.println("  RESULT");
  Serial.println("-----------------------------------------------------------");
  printScreenVerdict(screenFailures);
  Serial.printf("  SD CARD  : %s\n", sdPassed ? "PASS" : "FAIL (see above)");
  Serial.printf("  MICROPHONE: %s\n", microphonePassed
                ? "PASS" : "FAIL - unpowered by design on Rev 6, see above");
  Serial.println("-----------------------------------------------------------");
  Serial.println();
}
