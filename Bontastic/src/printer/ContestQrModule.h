#pragma once

#include <stdint.h>

void contestQrSetup();
void contestQrLoop();

// Interval (minutes, 0 = off) and QR content are read from the printer
// settings (contestMin / contestTxt), configurable via web UI / BLE.
