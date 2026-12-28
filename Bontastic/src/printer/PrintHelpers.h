#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <Arduino.h>
#include <string>

class PrintJob
{
public:
    PrintJob();
    ~PrintJob();
    PrintJob(const PrintJob &) = delete;
    PrintJob &operator=(const PrintJob &) = delete;
};

void printTextMessage(const uint8_t *data, size_t size, const char *sender, uint32_t timestamp,
                      const char *channel = nullptr);

std::string processTextForPrinter(const std::string &utf8);
void printPosition(double lat, double lon, int32_t alt);
void printNodeInfo(uint32_t num, const char *name);
void printBinaryPayload(const uint8_t *data, size_t size);
void printInfo(const char *label, const char *value);
void printerSetup();
bool printerTxBusy();
extern HardwareSerial &printerUart;
void printStartupLogo(bool standalone = true);
void updatePrinterPins(int rx, int tx);
std::string utf8ToIso88591(const std::string &utf8);
void printStyledText(const std::string &text);
void gsV0WithUpsideDown(uint16_t widthBytes, uint16_t height, const uint8_t *data, size_t len, bool upsideDown);
