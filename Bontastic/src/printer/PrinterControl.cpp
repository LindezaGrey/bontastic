#include "PrinterControl.h"
#include <Arduino.h>
#include <NimBLEAdvertising.h>
#include <NimBLEDevice.h>
#include <Preferences.h>
#include <Ticker.h>
#include <atomic>
#include <string>
#include "PrintHelpers.h"
#include "PrintMirror.h"
#include "Bontastic_Thermal.h"
#include "MeshtasticBLELogger.h"

#include "../mesh/MeshClient.h"

extern const char *localDeviceName;
extern Bontastic_Thermal printer;

static const char *serviceUuid = "5a1a0001-8f19-4a86-9a9e-7b4f7f9b0002";
static const char *fieldUuids[] = {
    "5a1a0002-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a0003-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a0004-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a0005-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a0006-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a0007-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a0008-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a0009-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a000a-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a000b-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a000c-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a000d-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a000e-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a000f-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a0010-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a0011-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a0012-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a001f-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a0020-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a0013-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a0014-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a001b-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a001c-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a001d-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a0019-8f19-4a86-9a9e-7b4f7f9b0002",
    "5a1a0025-8f19-4a86-9a9e-7b4f7f9b0002"};

enum SettingField : uint8_t
{
    HeatDots,
    HeatTime,
    HeatInterval,
    Density,
    BreakTime,
    LineHeight,
    FontSelect,
    SizeSelect,
    JustifySelect,
    Decorations,
    Feed,
    Charset,
    CodePage,
    PrintText,
    MeshName,
    MeshPin,
    MeshProto,
    MeshCoreName,
    MeshCorePin,
    ContestMin,
    ContestTxt,
    PrinterRxPin,
    PrinterTxPin,
    PrintQr,
    PrinterErrorPin,
    Flip180,
    FieldCount
};

static const uint16_t printerAppearance = 0x03C0;

static const char *meshLinkUuid = "5a1a0015-8f19-4a86-9a9e-7b4f7f9b0002";
static const char *deviceCommandUuid = "5a1a0026-8f19-4a86-9a9e-7b4f7f9b0002";
static const char *meshStatusUuid = "5a1a0021-8f19-4a86-9a9e-7b4f7f9b0002";
static const char *meshConnectUuid = "5a1a0022-8f19-4a86-9a9e-7b4f7f9b0002";
static const char *meshScanUuid = "5a1a0023-8f19-4a86-9a9e-7b4f7f9b0002";
static const char *printerFlushUuid = "5a1a0024-8f19-4a86-9a9e-7b4f7f9b0002";
static const char *bitmapUuid = "5a1a0016-8f19-4a86-9a9e-7b4f7f9b0002";
static const char *logUuid = "5a1a0017-8f19-4a86-9a9e-7b4f7f9b0002";
static const char *printerStatusUuid = "5a1a0018-8f19-4a86-9a9e-7b4f7f9b0002";
static const char *rawPrintUuid = "5a1a001a-8f19-4a86-9a9e-7b4f7f9b0002";
static const char *uartProbeUuid = "5a1a001e-8f19-4a86-9a9e-7b4f7f9b0002";

static NimBLEServer *printerServer;
static NimBLECharacteristic *characteristics[FieldCount];
static NimBLECharacteristic *meshLinkCharacteristic;
static NimBLECharacteristic *deviceCommandCharacteristic;
static NimBLECharacteristic *meshStatusCharacteristic;
static NimBLECharacteristic *meshConnectCharacteristic;
static NimBLECharacteristic *meshScanCharacteristic;
static NimBLECharacteristic *bitmapCharacteristic;
static NimBLECharacteristic *logCharacteristic;
static NimBLECharacteristic *printerStatusCharacteristic;
static NimBLECharacteristic *rawPrintCharacteristic;
static NimBLECharacteristic *uartProbeCharacteristic;
static NimBLECharacteristic *printerFlushCharacteristic;

static std::vector<uint8_t> uartProbeReply;
static void uartProbe(const uint8_t *data, size_t len)
{
    uartProbeReply.clear();
    if (len < 3)
    {
        return;
    }
    int rx = data[0];
    int tx = data[1];
    if (rx == tx || !GPIO_IS_VALID_GPIO(rx) || !GPIO_IS_VALID_OUTPUT_GPIO(tx))
        return;
    PrintJob job;
    size_t n = data[2];
    if (n > len - 3)
    {
        n = len - 3;
    }
    printerUart.end();
    printerUart.begin(9600, SERIAL_8N1, rx, tx);
    printerUart.write(&data[3], n);
    printerUart.flush();
    unsigned long t0 = millis();
    while (millis() - t0 < 500)
    {
        while (printerUart.available() > 0 && uartProbeReply.size() < 512)
        {
            uartProbeReply.push_back((uint8_t)printerUart.read());
        }
        delay(5);
    }
    printerSetup();
}

class UartProbeCallbacks : public NimBLECharacteristicCallbacks
{
    void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &) override
    {
        const std::string &v = c->getValue();
        uartProbe(reinterpret_cast<const uint8_t *>(v.data()), v.size());
    }

    void onRead(NimBLECharacteristic *c, NimBLEConnInfo &) override
    {
        if (!uartProbeReply.empty())
        {
            c->setValue(uartProbeReply.data(), uartProbeReply.size());
        }
        else
        {
            c->setValue((uint8_t *)nullptr, 0);
        }
    }
};

static UartProbeCallbacks uartProbeCallbacks;

class PrinterFlushCallbacks : public NimBLECharacteristicCallbacks
{
    void onWrite(NimBLECharacteristic *, NimBLEConnInfo &) override
    {
        PrintJob job;
        bleLog("Printer flush requested");
        static uint8_t nuls[256] = {0};
        for (int i = 0; i < 8; ++i)
        {
            printerUart.write(nuls, sizeof(nuls));
        }
        printerUart.flush();
        for (int i = 0; i < 4; ++i)
        {
            printerUart.write(0x1B);
            printerUart.write(0x40);
        }
        printerUart.flush();
        applyPrinterSettings();
        bleLog("Printer flushed");
    }
};

static PrinterFlushCallbacks printerFlushCallbacks;
static bool lastMeshLink;
enum class MeshAction { Idle, Reconnect, Disconnect, Scan };
static std::atomic<MeshAction> pendingMesh{MeshAction::Idle};

#ifdef BUILTIN_LED
static const int printerStatusLedPin = BUILTIN_LED;
#else
static const int printerStatusLedPin = 2;
#endif

static unsigned long ledSettleStart = 0;
static bool lastLedState = false;

static bool lastPrinterErrorState = false;
#if defined(ARDUINO_M5STACK_ATOMS3)
static constexpr uint8_t defaultRx = 1, defaultTx = 2;
#else
static constexpr uint8_t defaultRx = 16, defaultTx = 17;
#endif
static const PrinterSettings defaultSettings{11, 120, 40, 10, 2, 30, 0, 0, 0, 0, 0, 2, 23, "MO1_1dfd", "123456", 0, "", "123456", 15, "https://meshtastic.org/e/?add=true#CjESILQC2idq9-coIo9Sggdz78UgpetPU2o7-F2ITBLHMOyWGglib250YXN0aWMoATABEg8IATgDQANIAVAbaAHABgE", defaultRx, defaultTx, 22, 1};
static PrinterSettings printerSettings = defaultSettings;
static bool ledAvailable()
{
    return printerStatusLedPin != printerSettings.printerTxPin &&
           printerStatusLedPin != printerSettings.printerRxPin &&
           printerStatusLedPin != printerSettings.printerErrorPin;
}

static Preferences printerPrefs;
static bool prefsReady;

static_assert(sizeof(fieldUuids) / sizeof(*fieldUuids) == FieldCount);
static uint16_t bitmapHeight;
static uint32_t bitmapExpected;
static uint32_t bitmapReceived;
static std::string bitmapBuffer;
static const uint16_t bitmapWidth = 384;
static uint8_t bitmapHeader[8];
static uint8_t bitmapHeaderReceived;
static uint32_t bitmapLastLog;

static void handleBitmapChunk(const uint8_t *data, size_t len)
{
    if (!data || len == 0)
    {
        return;
    }

    if (bitmapExpected != 0 && len >= 2 && data[0] == 0x42 && data[1] == 0x4d)
    {
        bleLog("BMP restart");
        bitmapExpected = 0;
        bitmapReceived = 0;
        bitmapHeaderReceived = 0;
        bitmapBuffer.clear();
    }

    if (bitmapExpected == 0)
    {
        while (bitmapHeaderReceived < sizeof(bitmapHeader) && len > 0)
        {
            bitmapHeader[bitmapHeaderReceived++] = *data++;
            len--;
        }
        if (bitmapHeaderReceived < sizeof(bitmapHeader))
        {
            return;
        }
        if (bitmapHeader[0] != 0x42 || bitmapHeader[1] != 0x4d)
        {
            bitmapHeaderReceived = 0;
            return;
        }
        bitmapHeight = (uint16_t)bitmapHeader[2] | ((uint16_t)bitmapHeader[3] << 8);
        bitmapExpected = (uint32_t)bitmapHeader[4] | ((uint32_t)bitmapHeader[5] << 8) | ((uint32_t)bitmapHeader[6] << 16) | ((uint32_t)bitmapHeader[7] << 24);
        bitmapReceived = 0;
        bitmapLastLog = 0;
        bitmapBuffer.clear();
        bitmapBuffer.reserve(bitmapExpected);
        bleLogf("BMP start h=%u bytes=%lu", (unsigned)bitmapHeight, (unsigned long)bitmapExpected);
    }

    if (bitmapExpected == 0)
    {
        return;
    }

    size_t take = len;
    if (bitmapReceived + take > bitmapExpected)
    {
        take = bitmapExpected - bitmapReceived;
    }
    if (take > 0)
    {
        bitmapBuffer.append(reinterpret_cast<const char *>(data), take);
        bitmapReceived += take;
    }

    if (bitmapReceived == bitmapExpected)
    {
        PrintJob job;
        bleLog("BMP print");
        bool upsideDown = printerFlipActive();
        gsV0WithUpsideDown(bitmapWidth / 8, bitmapHeight,
                           reinterpret_cast<const uint8_t *>(bitmapBuffer.data()), bitmapBuffer.size(), upsideDown);
        printer.feed(2);
        bleLog("BMP done");
        bitmapExpected = 0;
        bitmapReceived = 0;
        bitmapHeaderReceived = 0;
        bitmapBuffer.clear();
    }
}

static void syncMeshLink(bool notify)
{
    if (!meshLinkCharacteristic)
    {
        return;
    }
    meshLinkCharacteristic->setValue(meshIsConnected() ? "1" : "0");
    if (notify)
    {
        meshLinkCharacteristic->notify();
    }
}

static const char *fieldLabel(uint8_t field)
{
    switch (field)
    {
    case HeatDots:
        return "HEAT_DOTS";
    case HeatTime:
        return "HEAT_TIME";
    case HeatInterval:
        return "HEAT_INTERVAL";
    case Density:
        return "DENSITY";
    case BreakTime:
        return "BREAK";
    case LineHeight:
        return "LINE_HEIGHT";
    case FontSelect:
        return "FONT";
    case SizeSelect:
        return "SIZE";
    case JustifySelect:
        return "JUSTIFY";
    case Decorations:
        return "DECOR";
    case Feed:
        return "FEED";
    case Charset:
        return "CHARSET";
    case CodePage:
        return "CODEPAGE";
    case PrintText:
        return "PRINT";
    case MeshName:
        return "MESH_NAME";
    case MeshPin:
        return "MESH_PIN";
    case MeshProto:
        return "MESH_PROTO";
    case MeshCoreName:
        return "MC_NAME";
    case MeshCorePin:
        return "MC_PIN";
    case ContestMin:
        return "CONTEST_MIN";
    case ContestTxt:
        return "CONTEST_TXT";
    case PrinterRxPin:
        return "PRINTER_RX";
    case PrinterTxPin:
        return "PRINTER_TX";
    case PrintQr:
        return "PRINT_QR";
    case PrinterErrorPin:
        return "PRINTER_ERR";
    default:
        return nullptr;
    }
}

static const char *fieldKeys[] = {
    "heatDots",
    "heatTime",
    "heatInterval",
    "density",
    "breakTime",
    "lineHeight",
    "font",
    "size",
    "justify",
    "decorations",
    nullptr,
    "charset",
    "codePage",
    nullptr,
    "meshName",
    "meshPin",
    "meshProtocol",
    "mcName",
    "mcPin",
    "contestMin",
    "contestQR",
    "printerRxPin",
    "printerTxPin",
    nullptr,
    "printerErrPin",
    "flip180"};

static_assert(sizeof(fieldKeys) / sizeof(*fieldKeys) == FieldCount);
static void *fieldSlot(uint8_t field);

static bool fieldIsString(uint8_t field)
{
    return field == MeshName || field == MeshPin || field == ContestTxt ||
           field == MeshCoreName || field == MeshCorePin;
}

static size_t fieldMaxLen(uint8_t field)
{
    switch (field)
    {
    case MeshName:
        return sizeof(printerSettings.meshName);
    case MeshPin:
        return sizeof(printerSettings.meshPin);
    case ContestTxt:
        return sizeof(printerSettings.contestTxt);
    case MeshCoreName:
        return sizeof(printerSettings.mcName);
    case MeshCorePin:
        return sizeof(printerSettings.mcPin);
    default:
        return 0;
    }
}

static void ensurePrefs()
{
    if (!prefsReady)
    {
        prefsReady = printerPrefs.begin("printer", false);
    }
}

static void loadSettings()
{
    printerSettings = defaultSettings;
    ensurePrefs();
    if (!prefsReady)
    {
        return;
    }
    for (uint8_t i = 0; i < FieldCount; ++i)
    {
        const char *key = fieldKeys[i];
        if (!key)
        {
            continue;
        }
        void *slot = fieldSlot(i);
        if (!slot)
        {
            continue;
        }
        if (fieldIsString(i))
        {
            String val = printerPrefs.getString(key, (const char *)slot);
            strlcpy((char *)slot, val.c_str(), fieldMaxLen(i));
        }
        else
        {
            *(uint8_t *)slot = printerPrefs.getUChar(key, *(uint8_t *)slot);
        }
    }
}

static void persistField(uint8_t field)
{
    const char *key = field < FieldCount ? fieldKeys[field] : nullptr;
    if (!key)
    {
        return;
    }
    ensurePrefs();
    if (!prefsReady)
    {
        return;
    }
    void *slot = fieldSlot(field);
    if (!slot)
    {
        return;
    }
    if (fieldIsString(field))
    {
        printerPrefs.putString(key, (char *)slot);
    }
    else
    {
        printerPrefs.putUChar(key, *(uint8_t *)slot);
    }
}

static void *fieldSlot(uint8_t field)
{
    switch (field)
    {
    case HeatDots:
        return &printerSettings.heatDots;
    case HeatTime:
        return &printerSettings.heatTime;
    case HeatInterval:
        return &printerSettings.heatInterval;
    case Density:
        return &printerSettings.density;
    case BreakTime:
        return &printerSettings.breakTime;
    case LineHeight:
        return &printerSettings.lineHeight;
    case FontSelect:
        return &printerSettings.font;
    case SizeSelect:
        return &printerSettings.size;
    case JustifySelect:
        return &printerSettings.justify;
    case Decorations:
        return &printerSettings.decorations;
    case Feed:
        return &printerSettings.feedRows;
    case Charset:
        return &printerSettings.charset;
    case CodePage:
        return &printerSettings.codePage;
    case MeshName:
        return printerSettings.meshName;
    case MeshPin:
        return printerSettings.meshPin;
    case MeshProto:
        return &printerSettings.meshProtocol;
    case MeshCoreName:
        return printerSettings.mcName;
    case MeshCorePin:
        return printerSettings.mcPin;
    case ContestMin:
        return &printerSettings.contestMin;
    case ContestTxt:
        return printerSettings.contestTxt;
    case PrinterRxPin:
        return &printerSettings.printerRxPin;
    case PrinterTxPin:
        return &printerSettings.printerTxPin;
    case PrinterErrorPin:
        return &printerSettings.printerErrorPin;
    case Flip180:
        return &printerSettings.flip180;
    case PrintText:
    case PrintQr:
        return nullptr;
    default:
        return nullptr;
    }
}

static uint16_t clampField(uint8_t field, int value)
{
    switch (field)
    {
    case HeatDots:
        return constrain(value, 0, 15);
    case HeatTime:
        return constrain(value, 0, 255);
    case HeatInterval:
        return constrain(value, 0, 255);
    case Density:
        return constrain(value, 0, 31);
    case BreakTime:
        return constrain(value, 0, 7);
    case LineHeight:
        return constrain(value, 24, 64);
    case FontSelect:
        return constrain(value, 0, 1);
    case SizeSelect:
        return constrain(value, 0, 2);
    case JustifySelect:
        return constrain(value, 0, 2);
    case Decorations:
        return constrain(value, 0, 31);
    case Flip180:
        return constrain(value, 0, 1);
    case Feed:
        return constrain(value, 0, 50);
    case Charset:
        return constrain(value, 0, 15);
    case CodePage:
        return constrain(value, 0, 47);
    case MeshProto:
        return constrain(value, 0, 2);
    case ContestMin:
        return constrain(value, 0, 255);
    case PrinterRxPin:
    case PrinterTxPin:
    case PrinterErrorPin:
        return constrain(value, 0, 40);
    case PrintText:
    case PrintQr:
        return 0;
    default:
        return value < 0 ? 0 : value;
    }
}

static NimBLECharacteristic *getCharacteristic(uint8_t field)
{
    if (field >= FieldCount)
    {
        return nullptr;
    }
    return characteristics[field];
}

static void syncField(uint8_t field, bool notify)
{
    NimBLECharacteristic *c = getCharacteristic(field);
    if (!c)
    {
        return;
    }
    void *slot = fieldSlot(field);
    if (fieldIsString(field))
    {
        c->setValue(std::string((char *)slot));
    }
    else
    {
        uint8_t val = slot ? *(uint8_t *)slot : 0;
        char buffer[8];
        size_t len = snprintf(buffer, sizeof(buffer), "%u", val);
        c->setValue(reinterpret_cast<uint8_t *>(buffer), len);
    }

    if (notify)
    {
        c->notify();
    }
}

static void logField(uint8_t field, uint16_t value)
{
    const char *label = fieldLabel(field);
    if (!label)
    {
        return;
    }
    if (fieldIsString(field))
    {
        printInfo(label, (char *)fieldSlot(field));
    }
    else
    {
        char text[12];
        snprintf(text, sizeof(text), "%u", value);
        printInfo(label, text);
    }
}

static void applyPrinterConfig()
{
    PrintJob job;
    printer.setHeatConfig(printerSettings.heatDots, printerSettings.heatTime, printerSettings.heatInterval);
    printer.setPrintDensity(printerSettings.density, printerSettings.breakTime);
    printer.setLineHeight(printerSettings.lineHeight);
    printer.setCharset(printerSettings.charset);
    printer.setCodePage(printerSettings.codePage);
    printer.setFont(printerSettings.font ? 'B' : 'A');
    printer.setSize(printerSettings.size == 0 ? 'S' : (printerSettings.size == 1 ? 'M' : 'L'));
    printer.justify(printerSettings.justify == 0 ? 'L' : (printerSettings.justify == 1 ? 'C' : 'R'));
    bool bold = printerSettings.decorations & 0x01;
    bool inverse = printerSettings.decorations & 0x02;
    bool strike = printerSettings.decorations & 0x04;
    bool doubleWidth = printerSettings.decorations & 0x08;
    bool upsideDown = printerFlipActive();
    if (bold)
    {
        printer.boldOn();
    }
    else
    {
        printer.boldOff();
    }
    if (inverse)
    {
        printer.inverseOn();
    }
    else
    {
        printer.inverseOff();
    }
    if (strike)
    {
        printer.strikeOn();
    }
    else
    {
        printer.strikeOff();
    }
    if (doubleWidth)
    {
        printer.doubleWidthOn();
    }
    else
    {
        printer.doubleWidthOff();
    }

    if (upsideDown)
    {
        printer.upsideDownOn();
    }
    else
    {
        printer.upsideDownOff();
    }
}

void applyPrinterSettings()
{
    applyPrinterConfig();
}

bool printerFlipActive()
{
    return (printerSettings.decorations & 0x10) || printerSettings.flip180;
}

static void applyFeed()
{
    uint8_t rows = printerSettings.feedRows;
    if (!rows)
    {
        return;
    }
    PrintJob job;
    printer.feed(rows);
    mirrorPrint(Paper::Feed, std::to_string(rows));
    printerSettings.feedRows = 0;
    syncField(Feed, true);
}

static void handleWrite(uint8_t field, const std::string &payload)
{
    if (payload.empty() && field != MeshCoreName && field != ContestTxt)
    {
        return;
    }
    if (field == PrintText)
    {
        PrintJob job;
        std::string processed = processTextForPrinter(payload);
        printStyledText(processed);
        printer.feed(2);
        mirrorPrint(Paper::Text, processed);
        return;
    }
    if (field == PrintQr)
    {
        PrintJob job;
        printer.qrSelectModel(2);
        printer.qrSetModuleSize(4);
        printer.qrSetErrorCorrection(48);
        printer.qrStoreData(reinterpret_cast<const uint8_t *>(payload.data()), payload.size());
        printer.qrPrint();
        printer.feed(2);
        mirrorPrint(Paper::Qr, payload);
        return;
    }
    if (fieldIsString(field))
    {
        char *slot = (char *)fieldSlot(field);
        strlcpy(slot, payload.c_str(), fieldMaxLen(field));
        syncField(field, true);
        persistField(field);
        logField(field, 0);
        return;
    }

    int value = atoi(payload.c_str());
    uint16_t clamped = clampField(field, value);
    if (field == Feed)
    {
        printerSettings.feedRows = static_cast<uint8_t>(clamped);
        logField(field, clamped);
        applyFeed();
        return;
    }
    uint8_t *slot = (uint8_t *)fieldSlot(field);
    if (!slot)
    {
        return;
    }
    if (*slot == clamped)
    {
        syncField(field, false);
        return;
    }
    *slot = static_cast<uint8_t>(clamped);
    syncField(field, true);
    if (field == MeshProto)
    {
        persistField(field);
        pendingMesh = MeshAction::Reconnect;
        logField(field, clamped);
        return;
    }
    if (field == PrinterRxPin || field == PrinterTxPin)
    {
        updatePrinterPins(printerSettings.printerRxPin, printerSettings.printerTxPin);
    }
    else if (field == PrinterErrorPin)
    {
        pinMode(printerSettings.printerErrorPin, INPUT);
    }
    else
    {
        applyPrinterConfig();
    }
    persistField(field);
    logField(field, clamped);
}

class SettingCallbacks : public NimBLECharacteristicCallbacks
{
public:
    explicit SettingCallbacks(uint8_t f) : field(f) {}

private:
    uint8_t field;

    void onRead(NimBLECharacteristic *, NimBLEConnInfo &) override
    {
        syncField(field, false);
    }

    void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &) override
    {
        handleWrite(field, c->getValue());
    }
};

class PrinterServerCallbacks : public NimBLEServerCallbacks
{
    void onConnect(NimBLEServer *, NimBLEConnInfo &) override
    {
        bleLogSetEnabled(true);
    }

    void onDisconnect(NimBLEServer *, NimBLEConnInfo &, int) override
    {
        disconnectPrintMirror();
        bleLogSetEnabled(false);
        NimBLEDevice::startAdvertising();
    }
};

static PrinterServerCallbacks serverCallbacks;

class DeviceCommandCallbacks : public NimBLECharacteristicCallbacks
{
    Ticker rebootTimer;

    void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &) override
    {
        std::string command = c->getValue();
        if (command == "reboot" && c == deviceCommandCharacteristic)
            rebootTimer.once_ms(250, [] { ESP.restart(); });
        else if (command == "reconnect" || command == "connect")
            pendingMesh = MeshAction::Reconnect;
        else if (command == "disconnect")
            pendingMesh = MeshAction::Disconnect;
        else if (command == "scan")
            pendingMesh = MeshAction::Scan;
    }
};

static DeviceCommandCallbacks deviceCommandCallbacks;

class BitmapCallbacks : public NimBLECharacteristicCallbacks
{
    void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &) override
    {
        const std::string &v = c->getValue();
        if (v.empty())
        {
            return;
        }
        handleBitmapChunk(reinterpret_cast<const uint8_t *>(v.data()), v.size());
    }
};

static BitmapCallbacks bitmapCallbacks;

class RawPrintCallbacks : public NimBLECharacteristicCallbacks
{
    void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &) override
    {
        const std::string &v = c->getValue();
        if (!v.empty())
        {
            PrintJob job;
            printerUart.write(reinterpret_cast<const uint8_t *>(v.data()), v.size());
        }
    }
};

static RawPrintCallbacks rawPrintCallbacks;

void setupPrinterControl()
{
    if (printerServer)
    {
        return;
    }
    printerServer = NimBLEDevice::createServer();
    printerServer->setCallbacks(&serverCallbacks, false);
    printerServer->advertiseOnDisconnect(true);

    NimBLEService *service = printerServer->createService(serviceUuid);
    for (uint8_t i = 0; i < FieldCount; ++i)
    {
        if (i == PrintText || i == PrintQr)
        {
            characteristics[i] = service->createCharacteristic(fieldUuids[i], NIMBLE_PROPERTY::WRITE);
        }
        else
        {
            characteristics[i] = service->createCharacteristic(fieldUuids[i], NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::NOTIFY);
        }
        characteristics[i]->setCallbacks(new SettingCallbacks(i));
    }

    meshLinkCharacteristic = service->createCharacteristic(meshLinkUuid, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    lastMeshLink = meshIsConnected();
    syncMeshLink(false);

    meshStatusCharacteristic = service->createCharacteristic(meshStatusUuid, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    deviceCommandCharacteristic = service->createCharacteristic(deviceCommandUuid, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::NOTIFY);
    deviceCommandCharacteristic->setCallbacks(&deviceCommandCallbacks);

    meshConnectCharacteristic = service->createCharacteristic(meshConnectUuid, NIMBLE_PROPERTY::WRITE);
    meshConnectCharacteristic->setCallbacks(&deviceCommandCallbacks);

    meshScanCharacteristic = service->createCharacteristic(meshScanUuid, NIMBLE_PROPERTY::READ);
    meshAttach(meshStatusCharacteristic, meshScanCharacteristic);

    bitmapCharacteristic = service->createCharacteristic(bitmapUuid, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
    bitmapCharacteristic->setCallbacks(&bitmapCallbacks);

    logCharacteristic = service->createCharacteristic(logUuid, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    bleLogAttachCharacteristic(logCharacteristic);

    rawPrintCharacteristic = service->createCharacteristic(rawPrintUuid, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
    rawPrintCharacteristic->setCallbacks(&rawPrintCallbacks);

    uartProbeCharacteristic = service->createCharacteristic(uartProbeUuid, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
    uartProbeCharacteristic->setCallbacks(&uartProbeCallbacks);

    printerFlushCharacteristic = service->createCharacteristic(printerFlushUuid, NIMBLE_PROPERTY::WRITE);
    printerFlushCharacteristic->setCallbacks(&printerFlushCallbacks);

    printerStatusCharacteristic = service->createCharacteristic(printerStatusUuid, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    printerStatusCharacteristic->setValue(lastPrinterErrorState ? "1" : "0");

    setupPrintMirror(service);
    service->start();
    loadSettings();
    pinMode(printerSettings.printerErrorPin, INPUT);
    if (ledAvailable())
    {
        pinMode(printerStatusLedPin, OUTPUT);
        digitalWrite(printerStatusLedPin, LOW);
    }
    for (uint8_t i = 0; i < FieldCount; ++i)
    {
        syncField(i, false);
    }
    NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
    NimBLEAdvertisementData advData;
    advData.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
    advData.setAppearance(printerAppearance);
    advData.setName(localDeviceName ? localDeviceName : "Bontastic Printer");
    advData.addServiceUUID(serviceUuid);
    adv->setAdvertisementData(advData);

    NimBLEAdvertisementData scanData;
    scanData.addServiceUUID(serviceUuid);
    adv->setScanResponseData(scanData);

    NimBLEDevice::startAdvertising();
}

void printerControlLoop()
{
    if (ledAvailable())
    {
        bool busy = printerTxBusy();
        if (busy)
        {
            ledSettleStart = millis();
        }
        bool ledOn = busy || (lastLedState && millis() - ledSettleStart < 200);
        if (ledOn != lastLedState)
        {
            lastLedState = ledOn;
            digitalWrite(printerStatusLedPin, ledOn ? HIGH : LOW);
        }
    }

    auto action = pendingMesh.exchange(MeshAction::Idle);
    if (action == MeshAction::Scan)
    {
        scanMesh();
        deviceCommandCharacteristic->notify(std::string("scanned"));
    }
    else if (action == MeshAction::Disconnect)
    {
        disconnectMesh();
        deviceCommandCharacteristic->notify(std::string("disconnected"));
    }
    else if (action == MeshAction::Reconnect)
    {
        lastMeshLink = false;
        meshLinkCharacteristic->setValue("0");
        meshLinkCharacteristic->notify();
        connectMesh(false);
        deviceCommandCharacteristic->notify(std::string(meshIsConnected() ? "connected" : "failed"));
    }

    bool linked = meshIsConnected();
    if (linked != lastMeshLink)
    {
        lastMeshLink = linked;
        syncMeshLink(true);
    }

    bool currentErrorState = (digitalRead(printerSettings.printerErrorPin) == HIGH);
    if (currentErrorState != lastPrinterErrorState)
    {
        lastPrinterErrorState = currentErrorState;
        printerStatusCharacteristic->setValue(currentErrorState ? "1" : "0");
        printerStatusCharacteristic->notify();
        if (currentErrorState)
        {
            bleLog("Printer Error: No Paper");
            sendMeshNotification("Alert no paper!");
        }
        else
        {
            bleLog("Printer Error Cleared");
        }
    }
}

const PrinterSettings &getPrinterSettings()
{
    return printerSettings;
}

bool printerErrorActive()
{
    return lastPrinterErrorState;
}
