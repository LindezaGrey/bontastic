#include "PrintHelpers.h"
#include "PrintMirror.h"
#include "Bontastic_Thermal.h"
#include "PrinterControl.h"
#include "src/printer/assets/40c3.h"
#include "MeshtasticBLELogger.h"
#include "EmojiTable.h"
#include <atomic>
#include <time.h>
#include <vector>
#include <sstream>

HardwareSerial &printerUart = Serial2;
Bontastic_Thermal printer(&printerUart);
static std::atomic<int> idleTxSpace{0};

static SemaphoreHandle_t printMutex = xSemaphoreCreateRecursiveMutex();

PrintJob::PrintJob()
{
    xSemaphoreTakeRecursive(printMutex, portMAX_DELAY);
}

PrintJob::~PrintJob()
{
    xSemaphoreGiveRecursive(printMutex);
}

static uint8_t reverseBits(uint8_t b)
{
    b = (uint8_t)((b & 0xF0) >> 4) | (uint8_t)((b & 0x0F) << 4);
    b = (uint8_t)((b & 0xCC) >> 2) | (uint8_t)((b & 0x33) << 2);
    b = (uint8_t)((b & 0xAA) >> 1) | (uint8_t)((b & 0x55) << 1);
    return b;
}

void gsV0WithUpsideDown(uint16_t widthBytes, uint16_t height, const uint8_t *data, size_t len, bool upsideDown)
{
    PrintJob job;
    if (!data || !len)
    {
        return;
    }
    size_t expected = (size_t)widthBytes * (size_t)height;
    if (!upsideDown || len != expected)
    {
        printer.gsV0(0, widthBytes, height, data, len);
        return;
    }

    std::string flipped;
    flipped.resize(len);
    const size_t rowBytes = widthBytes;
    for (uint16_t y = 0; y < height; y++)
    {
        size_t srcRow = (size_t)(height - 1 - y) * rowBytes;
        size_t dstRow = (size_t)y * rowBytes;
        for (uint16_t xb = 0; xb < widthBytes; xb++)
        {
            uint8_t v = data[srcRow + (rowBytes - 1 - xb)];
            flipped[dstRow + xb] = (char)reverseBits(v);
        }
    }

    printer.gsV0(0, widthBytes, height, reinterpret_cast<const uint8_t *>(flipped.data()), flipped.size());
}

bool printerTxBusy()
{
    return printerUart.availableForWrite() < idleTxSpace.load();
}

void updatePrinterPins(int rx, int tx)
{
    PrintJob job;
    printerUart.end();
    printerUart.setTxBufferSize(1024);
    printerUart.begin(9600, SERIAL_8N1, rx, tx);
    idleTxSpace = printerUart.availableForWrite();
    printer.begin();
    applyPrinterSettings();
}

void printerSetup()
{
    const PrinterSettings &settings = getPrinterSettings();
    updatePrinterPins(settings.printerRxPin, settings.printerTxPin);
}

void printStartupLogo(bool standalone)
{
    PrintJob job;
    bleLog("Printing 40C3 logo");
    gsV0WithUpsideDown(x40c3_width / 8, x40c3_height, x40c3_data, sizeof(x40c3_data), printerFlipActive());
    printer.feed(2);
    if (standalone)
        mirrorPrint(Paper::Logo);
}

std::string processTextForPrinter(const std::string &utf8)
{
    std::string result;
    result.reserve(utf8.size());
    size_t i = 0;
    while (i < utf8.size())
    {
        uint8_t c = utf8[i];
        if (c < 0x80)
        {
            result += (char)c;
            i++;
            continue;
        }

        uint32_t cp = 0;
        size_t next_i = i;

        if ((c & 0xE0) == 0xC0)
        {
            if (i + 1 < utf8.size())
            {
                cp = ((c & 0x1F) << 6) | (utf8[i + 1] & 0x3F);
                next_i += 2;
            }
            else
            {
                i++;
                continue;
            }
        }
        else if ((c & 0xF0) == 0xE0)
        {
            if (i + 2 < utf8.size())
            {
                cp = ((c & 0x0F) << 12) | ((utf8[i + 1] & 0x3F) << 6) | (utf8[i + 2] & 0x3F);
                next_i += 3;
            }
            else
            {
                i++;
                continue;
            }
        }
        else if ((c & 0xF8) == 0xF0)
        {
            if (i + 3 < utf8.size())
            {
                cp = ((c & 0x07) << 18) | ((utf8[i + 1] & 0x3F) << 12) | ((utf8[i + 2] & 0x3F) << 6) | (utf8[i + 3] & 0x3F);
                next_i += 4;
            }
            else
            {
                i++;
                continue;
            }
        }
        else
        {
            i++;
            continue;
        }

        if (cp >= 0x80 && cp <= 0xFF)
        {
            result += (char)cp;
            i = next_i;
            continue;
        }

        bool found = false;
        for (const auto &entry : emojiTable)
        {
            if (entry.codepoint == cp)
            {
                result += entry.shortcode;
                found = true;
                break;
            }
        }

        if (!found)
        {

            if (cp > 0xFF)
            {
                result += "[?]";
            }
            else
            {
                result += '?';
            }
        }
        i = next_i;
    }
    return result;
}

static int getCharsPerLine()
{
    const PrinterSettings &settings = getPrinterSettings();

    int baseChars = (settings.font != 0) ? 42 : 32;

    bool isDoubleWidth = (settings.size == 2) || (settings.decorations & 0x08);

    if (isDoubleWidth)
    {
        return baseChars / 2;
    }
    return baseChars;
}

static std::vector<std::string> wrapText(const std::string &text, size_t maxWidth)
{
    std::vector<std::string> lines;
    size_t start = 0;
    size_t len = text.length();

    while (start < len)
    {
        size_t end = text.find('\n', start);
        if (end == std::string::npos)
            end = len;

        std::string line = text.substr(start, end - start);
        if (!line.empty() && line.back() == '\r')
            line.pop_back();

        if (line.empty())
        {
            lines.push_back("");
            start = end + 1;
            continue;
        }

        size_t lineStart = 0;
        while (lineStart < line.length())
        {
            if (line.length() - lineStart <= maxWidth)
            {
                lines.push_back(line.substr(lineStart));
                break;
            }

            size_t breakPoint = line.rfind(' ', lineStart + maxWidth);
            if (breakPoint == std::string::npos || breakPoint < lineStart)
            {
                breakPoint = lineStart + maxWidth;
            }

            lines.push_back(line.substr(lineStart, breakPoint - lineStart));
            lineStart = breakPoint;
            if (lineStart < line.length() && line[lineStart] == ' ')
            {
                lineStart++;
            }
        }

        start = end + 1;
    }
    return lines;
}

void printStyledText(const std::string &text)
{
    bool upsideDown = printerFlipActive();
    if (upsideDown)
    {
        std::vector<std::string> lines = wrapText(text, getCharsPerLine());
        for (auto it = lines.rbegin(); it != lines.rend(); ++it)
        {
            printer.println(it->c_str());
        }
    }
    else
    {
        printer.println(text.c_str());
    }
}

void printTextMessage(const uint8_t *data, size_t size, const char *sender, uint32_t timestamp,
                      const char *channel)
{
    PrintJob job;
    bleLogf("TEXT %u bytes", (unsigned)size);

    Serial.printf("MSG %s %s %u: %.*s\n",
                  sender && sender[0] ? sender : "?",
                  channel && channel[0] ? channel : "direct",
                  (unsigned)timestamp,
                  (int)size, (const char *)data);

    time_t t = (time_t)timestamp;
    struct tm *tm = localtime(&t);
    char timeBuf[16];
    strftime(timeBuf, sizeof(timeBuf), "%d.%m. %H:%M", tm);

    std::string utf8((const char *)data, size);
    std::string processed = processTextForPrinter(utf8);
    std::vector<std::string> lines = wrapText(processed, getCharsPerLine());

    std::string tag = processTextForPrinter(channel && channel[0] ? channel : "direct");
    tag.resize(std::min<size_t>(tag.size(), 25));
    std::string senderStr = processTextForPrinter(sender && sender[0] ? sender : "?");
    senderStr.resize(std::min(senderStr.size(), 42 - (4 + strlen(timeBuf) + tag.size())));

    bool upsideDown = printerFlipActive();

    auto printHeader = [&]()
    {
        printer.setSize('S');
        printer.doubleWidthOff();
        printer.setFont('B');
        printer.inverseOn();
        printer.print((" " + senderStr + " ").c_str());
        printer.inverseOff();
        printer.print(" ");
        printer.print(timeBuf);
        printer.print(" ");
        printer.println(tag.c_str());
        applyPrinterSettings();
    };

    if (upsideDown)
    {
        for (auto it = lines.rbegin(); it != lines.rend(); ++it)
        {
            printer.println(it->c_str());
        }
        printHeader();
    }
    else
    {
        printHeader();
        for (const auto &line : lines)
        {
            printer.println(line.c_str());
        }
    }
    printer.feed(1);
    std::string message = senderStr + '\0' + timeBuf + " " + tag + '\0';
    for (const auto &line : lines)
    {
        message += line.c_str();
        message += '\n';
    }
    mirrorPrint(Paper::Mesh, message);
}

void printPosition(double lat, double lon, int32_t alt)
{
    bleLogf("POS lat=%.7f lon=%.7f alt=%ld", lat, lon, (long)alt);
}

void printNodeInfo(uint32_t num, const char *name)
{
    bleLogf("NODE %lu %s", (unsigned long)num, name ? name : "");

    PrintJob job;
    printer.print("NODE ");
    printer.print(num);
    printer.print(" ");
    printer.println(name);
    mirrorPrint(Paper::Info, "NODE " + std::to_string(num) + " " + (name ? name : ""));
}

void printBinaryPayload(const uint8_t *data, size_t size)
{
    bleLogf("BIN %u bytes", (unsigned)size);
}

void printInfo(const char *label, const char *value)
{
    bleLogf("%s: %s", label ? label : "", value ? value : "");
    PrintJob job;

    printer.print(label);
    printer.print(": ");
    printer.println(value);
    std::string key = label ? label : "";
    bool pin = key == "MESH_PIN" || key == "MC_PIN";
    mirrorPrint(Paper::Info, key + ": " + (pin ? "******" : (value ? value : "")));
}
