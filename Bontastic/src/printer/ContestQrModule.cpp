#include "ContestQrModule.h"

#include <Arduino.h>
#include <string>

#include "Bontastic_Thermal.h"
#include "PrinterControl.h"
#include "PrintHelpers.h"
#include "src/printer/assets/40c3.h"

extern Bontastic_Thermal printer;

static uint32_t nextAt;

void contestQrSetup()
{
    nextAt = 0;
}

void contestQrLoop()
{
    // Interval/content come from the persisted printer settings
    // (web UI / BLE characteristic). 0 minutes disables the printout.
    const PrinterSettings &settings = getPrinterSettings();
    const uint32_t intervalMinutes = settings.contestMin;
    const char *content = settings.contestTxt;
    if (!intervalMinutes || !content || !content[0])
    {
        return;
    }

    // Don't hammer an out-of-paper printer.
    if (printerErrorActive())
    {
        return;
    }

    uint32_t now = millis();
    if (static_cast<int32_t>(now - nextAt) < 0)
    {
        return;
    }

    PrintJob job; // hold the printer for the whole QR sheet
    bool upsideDown = (settings.decorations & 0x10) != 0;
    gsV0WithUpsideDown(x40c3_width / 8, x40c3_height, x40c3_data, sizeof(x40c3_data), upsideDown);
    printer.feed(2);
    printer.justify('C');
    printer.qrSelectModel(2);
    printer.qrSetModuleSize(4);
    printer.qrSetErrorCorrection(48);
    printer.qrStoreData(reinterpret_cast<const uint8_t *>(content), strlen(content));
    printer.qrPrint();
    printer.println(F("Hint for the badge"));
    printer.feed(2);
    applyPrinterSettings();

    // Schedule relative to the scheduled time (not the actual print time)
    // so drift doesn't accumulate across cycles.
    nextAt += intervalMinutes * 60UL * 1000UL;
    if (static_cast<int32_t>(now - nextAt) >= 0)
    {
        // We fell far behind (e.g. long paper outage); resync to now.
        nextAt = now + intervalMinutes * 60UL * 1000UL;
    }
}
