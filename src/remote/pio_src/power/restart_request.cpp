#include "power/restart_request.h"

#include <Arduino.h>

volatile bool restartPending = false;
volatile bool hardRestartPending = false;
