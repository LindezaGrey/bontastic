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
  // USB serial for crash backtraces / diagnostics (app logs go over BLE)
  Serial.begin(115200);

  NimBLEDevice::init(localDeviceName);
  setupPrinterControl();
  printerSetup();
  bleLog("Boot");

#ifdef ENABLE_CONTEST_QR_MODULE
  contestQrSetup(); // interval/content come from settings (contestMin / contestQR)
#endif

  NimBLEDevice::deleteAllBonds();
  bleLog("Cleared bonds");
  NimBLEDevice::setMTU(512);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_KEYBOARD_ONLY);
  NimBLEDevice::setSecurityPasskey(atoi(getPrinterSettings().meshPin));

  // Pick the mesh protocol from settings (Meshtastic / MeshCore / none)
  meshSetClient(meshCreateClient());
  MeshClient *mesh = meshGetClient();
  if (mesh)
  {
    bleLogf("Mesh protocol: %s", mesh->protocolName());
    if (!mesh->connect())
    {
      bleLog("Mesh connect failed (continuing without mesh)");
    }
  }
  else
  {
    bleLog("Mesh link disabled");
  }

  printStartupLogo();
}

void loop()
{
  printerControlLoop();

#ifdef ENABLE_CONTEST_QR_MODULE
  contestQrLoop();
#endif

  // Always read the active client: it changes at runtime via the web UI
  // (connect/disconnect/protocol switch).
  MeshClient *mesh = meshGetClient();
  if (mesh)
  {
    mesh->loop();
  }
}
