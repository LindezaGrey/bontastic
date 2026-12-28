#include "NimBLEDevice.h"
#include "Arduino.h"
#include "src/printer/PrintHelpers.h"
#include "src/printer/PrinterControl.h"
#include "src/printer/MeshtasticBLELogger.h"
#include "src/mesh/MeshClient.h"

#define ENABLE_CONTEST_QR_MODULE
#ifdef ENABLE_CONTEST_QR_MODULE
#include "src/printer/ContestQrModule.h"
#endif

const char *localDeviceName = "Bontastic Printer";

void setup()
{
  Serial.begin(115200);
  NimBLEDevice::init(localDeviceName);
  NimBLEDevice::setMTU(512);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_KEYBOARD_ONLY);
  setupPrinterControl();
  printerSetup();
  bleLog("Boot");

#ifdef ENABLE_CONTEST_QR_MODULE
  contestQrSetup();
#endif

  connectMesh(true);
  printerControlLoop();
  if (!printerErrorActive())
    printStartupLogo();
}

void loop()
{
  printerControlLoop();
#ifdef ENABLE_CONTEST_QR_MODULE
  contestQrLoop();
#endif
  meshLoop();
}
