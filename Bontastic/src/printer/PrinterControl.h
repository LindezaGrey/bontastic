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
    char meshName[32];
    char meshPin[16];
    uint8_t meshProtocol;
    char mcName[32];
    char mcPin[16];
    uint8_t contestMin;
    char contestTxt[200];
    uint8_t printerRxPin;
    uint8_t printerTxPin;
    uint8_t printerErrorPin;
    uint8_t flip180;
};

void setupPrinterControl();
void printerControlLoop();
bool printerErrorActive();
const PrinterSettings &getPrinterSettings();
void applyPrinterSettings();
bool printerFlipActive();
