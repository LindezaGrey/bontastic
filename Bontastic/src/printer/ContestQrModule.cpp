#include "ContestQrModule.h"

#include <Arduino.h>

#include "Bontastic_Thermal.h"
#include "PrinterControl.h"
#include "PrintHelpers.h"
#include "PrintMirror.h"

extern Bontastic_Thermal printer;

static uint32_t nextAt;
static uint32_t interval;

void contestQrSetup()
{
    interval = getPrinterSettings().contestMin * 60000UL;
    nextAt = millis() + interval;
}

void contestQrLoop()
{
    const PrinterSettings &settings = getPrinterSettings();
    const uint32_t intervalMinutes = settings.contestMin;
    if (interval != intervalMinutes * 60000UL)
        contestQrSetup();
    if (!interval || !settings.contestTxt[0])
    {
        return;
    }

    if (printerErrorActive())
    {
        return;
    }

    uint32_t now = millis();
    if (static_cast<int32_t>(now - nextAt) < 0)
    {
        return;
    }

    PrintJob job;
    const std::string content = settings.contestTxt;
    bool flipped = printerFlipActive();
    if (!flipped)
        printStartupLogo(false);
    printer.justify('C');
    if (flipped)
        printer.println(F("Hint for the badge"));
    printer.qrSelectModel(2);
    printer.qrSetModuleSize(4);
    printer.qrSetErrorCorrection(48);
    printer.qrStoreData(reinterpret_cast<const uint8_t *>(content.data()), content.size());
    printer.qrPrint();
    if (!flipped)
        printer.println(F("Hint for the badge"));
    printer.feed(2);
    if (flipped)
        printStartupLogo(false);
    mirrorPrint(Paper::Timed, content);
    applyPrinterSettings();

    nextAt += interval;
    if (static_cast<int32_t>(millis() - nextAt) >= 0)
    {
        nextAt = millis() + interval;
    }
}
