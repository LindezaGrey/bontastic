#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <Arduino.h>

// Serialize printer access between the main loop (big raster prints) and the
// BLE host task (web-UI-triggered prints/config). Recursive: a job may call
// other guarded helpers. ALWAYS hold via PrintJob (RAII).
class PrintJob
{
public:
    explicit PrintJob(TickType_t maxWait = pdMS_TO_TICKS(15000));
    ~PrintJob();
    bool ok() const { return held; }

private:
    bool held;
};

#include <Arduino.h>
#include <string>

void printTextMessage(const uint8_t *data, size_t size, const char *sender, uint32_t timestamp,
                      const char *channel = nullptr); // empty/null = "direct"

std::string processTextForPrinter(const std::string &utf8);
void printPosition(double lat, double lon, int32_t alt);
void printNodeInfo(uint32_t num, const char *name);
void printBinaryPayload(const uint8_t *data, size_t size);
void printInfo(const char *label, const char *value);
void printerSetup();
extern HardwareSerial &printerUart; // printer's own UART (never the USB console)
void printStartupLogo();
void updatePrinterPins(int rx, int tx);
std::string utf8ToIso88591(const std::string &utf8);
void printStyledText(const std::string &text);
void gsV0WithUpsideDown(uint16_t widthBytes, uint16_t height, const uint8_t *data, size_t len, bool upsideDown);
