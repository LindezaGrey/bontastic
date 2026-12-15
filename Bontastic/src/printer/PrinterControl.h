#pragma once

#include <stdint.h>

struct PrinterSettings
{
    uint8_t heatDots;
    uint8_t heatTime;
    uint8_t heatInterval;
    uint8_t density;
    uint8_t breakTime;
    uint8_t lineHeight;
    uint8_t font;
    uint8_t size;
    uint8_t justify;
    uint8_t decorations;
    uint8_t feedRows;
    uint8_t charset;
    uint8_t codePage;
    char meshName[32];    // Meshtastic: node name to connect to
    char meshPin[16];     // Meshtastic: pairing PIN
    uint8_t meshProtocol; // 0 = Meshtastic, 1 = MeshCore
    char mcName[32];      // MeshCore: node name to connect to (empty = any MeshCore node)
    char mcPin[16];       // MeshCore: pairing PIN
    uint8_t contestMin;   // minutes between timed QR printouts (0 = off)
    char contestTxt[200]; // QR content for the timed printout
    uint8_t printerRxPin;
    uint8_t printerTxPin;
    uint8_t printerErrorPin;
    uint8_t flip180;      // printer mounted upside-down: rotate all output 180°
};

#include "../mesh/MeshClient.h"

void setupPrinterControl();
void printerControlLoop();
bool printerErrorActive(); // true while paper-out error is latched
const PrinterSettings &getPrinterSettings();
void applyPrinterSettings();
bool printerFlipActive(); // true when output must be rotated 180° (mount or decoration)
