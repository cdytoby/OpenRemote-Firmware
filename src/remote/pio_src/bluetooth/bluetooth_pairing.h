#pragma once

#include <Arduino.h>

extern bool bleForgetPairingPending;
extern volatile bool bleBonded;
extern bool blePairingMode;
extern unsigned long blePairingUntilMs;
extern bool blePairingSleepHeld;
extern volatile bool bleBondStateSavePending;

void startBluetoothPairing();
void forgetBluetoothPairing();
void serviceForgetBluetoothPairing(unsigned long now);
