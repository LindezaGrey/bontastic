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

static MeshClient *mesh = nullptr;

void setup()
{
  NimBLEDevice::init(localDeviceName);
  setupPrinterControl();
  printerSetup();
  bleLog("Boot");

#ifdef ENABLE_CONTEST_QR_MODULE
  contestQrSetup();
  contestQrSetIntervalMinutes(15);
  contestQrSetContent("https://meshtastic.org/e/?add=true#CjESILQC2idq9-coIo9Sggdz78UgpetPU2o7-F2ITBLHMOyWGglib250YXN0aWMoATABEg8IATgDQANIAVAbaAHABgE");
#endif

  NimBLEDevice::deleteAllBonds();
  bleLog("Cleared bonds");
  NimBLEDevice::setMTU(512);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_KEYBOARD_ONLY);
  NimBLEDevice::setSecurityPasskey(atoi(getPrinterSettings().meshPin));

  // Pick the mesh protocol from settings (Meshtastic / MeshCore)
  mesh = meshCreateClient();
  meshSetClient(mesh);
  bleLogf("Mesh protocol: %s", mesh->protocolName());
  if (!mesh->connect())
  {
    bleLog("Mesh connect failed (continuing without mesh)");
  }

  printStartupLogo();
}

void loop()
{
  printerControlLoop();

#ifdef ENABLE_CONTEST_QR_MODULE
  contestQrLoop();
#endif

  if (mesh)
  {
    mesh->loop();
  }
}
