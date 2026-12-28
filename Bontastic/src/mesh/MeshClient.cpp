#include <Arduino.h>
#include "MeshClient.h"
#include "MeshtasticClient.h"
#include "MeshCoreClient.h"
#include "../printer/PrinterControl.h"
#include "../printer/MeshtasticBLELogger.h"

static MeshtasticClient meshtastic;
static MeshCoreClient meshCore;
static MeshClient *active;
static NimBLEClient *client;
static NimBLECharacteristic *statusPort;
static NimBLECharacteristic *scanPort;
static unsigned long retryAt;
static unsigned long retryDelay;
static bool ready;

void meshAttach(NimBLECharacteristic *status, NimBLECharacteristic *results)
{
    statusPort = status;
    scanPort = results;
    status->setValue("idle");
    results->setValue("[]");
}

void meshSetStatus(const char *status)
{
    bleLogf("Mesh: %s", status);
    statusPort->setValue(status);
    statusPort->notify();
}

class MeshCallbacks : public NimBLEClientCallbacks
{
    void onPassKeyEntry(NimBLEConnInfo &info) override
    {
        const auto &s = getPrinterSettings();
        NimBLEDevice::injectPassKey(info, atoi(active == &meshCore ? s.mcPin : s.meshPin));
    }
} callbacks;

class MeshScan : public NimBLEScanCallbacks
{
public:
    std::string name, results;
    NimBLEAddress address{};
    unsigned reports = 0;

    void onResult(const NimBLEAdvertisedDevice *device) override
    {
        ++reports;
        const std::string found = device->getName();
        static const NimBLEUUID nus("6e400001-b5a3-f393-e0a9-e50e24dcca9e");
        static const NimBLEUUID mesh("6ba1b218-15a8-461f-9fa8-5dcae273eafd");
        bool mc = device->isAdvertisingService(nus);
        bool match = name.empty() ? active == &meshCore && mc : found == name;
        if (match && address.isNull())
            address = device->getAddress();

        if (!match && !mc && !device->isAdvertisingService(mesh))
            return;
        std::string addr = device->getAddress().toString();
        if (results.find(addr) != std::string::npos)
            return;
        std::string escaped;
        for (unsigned char c : found)
        {
            if (c == '"' || c == '\\')
                escaped += '\\';
            if (c >= 32)
                escaped += c;
        }
        std::string item = "{\"name\":\"" + escaped + "\",\"addr\":\"" + addr + "\",\"mc\":" + (mc ? "true}" : "false}");
        if (results.size() + item.size() + 2 <= 512)
        {
            if (results.size() > 1)
                results += ',';
            results += item;
        }
    }
} meshScan;

static NimBLEAddress discover(const std::string &name, int attempts)
{
    auto *scan = NimBLEDevice::getScan();
    scan->setActiveScan(true);
    scan->setScanCallbacks(&meshScan);
    scan->setMaxResults(0);
    meshScan.name = name;
    meshScan.address = NimBLEAddress{};
    meshScan.results = "[";
    meshSetStatus("scanning");
    for (int i = 1; i <= attempts && meshScan.address.isNull(); ++i)
    {
        meshScan.reports = 0;
        scan->getResults(5000, false);
        bleLogf("Scan %d/%d: %u reports", i, attempts, meshScan.reports);
    }
    meshScan.results += ']';
    scanPort->setValue(meshScan.results);
    return meshScan.address;
}

void scanMesh()
{
    discover("", 1);
    meshSetStatus(meshIsConnected() ? "connected" : "scan complete");
}

bool meshIsConnected()
{
    return ready && client->isConnected();
}

static bool closeLink()
{
    ready = false;
    if (!client)
        return true;
    if (client->isConnected())
        client->disconnect();
    unsigned long start = millis();
    while (client->getConnHandle() != BLE_HS_CONN_HANDLE_NONE && millis() - start < 3000)
        delay(10);
    return client->getConnHandle() == BLE_HS_CONN_HANDLE_NONE;
}

void disconnectMesh()
{
    active = nullptr;
    meshSetStatus(closeLink() ? "disconnected" : "disconnect failed");
}

static bool openLink(bool startup, int attempts)
{
    if (!closeLink())
    {
        meshSetStatus("disconnect failed");
        return false;
    }
    const auto &s = getPrinterSettings();
    bool mc = active == &meshCore;
    NimBLEDevice::setSecurityAuth(mc, mc, mc);
    NimBLEDevice::setSecurityPasskey(atoi(mc ? s.mcPin : s.meshPin));
    auto address = discover(mc ? s.mcName : s.meshName, attempts);
    if (address.isNull())
    {
        meshSetStatus("Target not found");
        return false;
    }
    if (!client)
        client = NimBLEDevice::createClient();
    if (!client)
    {
        meshSetStatus("BLE client unavailable");
        return false;
    }
    client->setClientCallbacks(&callbacks, false);
    meshSetStatus("connecting");
    if (!client->connect(address))
    {
        meshSetStatus("connect failed");
        return false;
    }
    meshSetStatus("pairing");
    if (!client->secureConnection())
    {
        if (mc && client->isConnected())
            NimBLEDevice::deleteBond(address);
        if (!mc || !client->isConnected() || !client->secureConnection())
        {
            meshSetStatus("pairing failed");
            return false;
        }
    }
    meshSetStatus("configuring");
    if (!active->configure(client, startup))
        return false;
    if (!client->isConnected())
        meshSetStatus("disconnected");
    return client->isConnected();
}

static void attempt(bool startup, int scans)
{
    if (openLink(startup, scans))
    {
        ready = true;
        retryDelay = 15000;
        meshSetStatus("connected");
        return;
    }
    closeLink();
    retryAt = millis() + retryDelay;
    retryDelay = std::min(retryDelay * 2, 60000UL);
}

void connectMesh(bool startup)
{
    uint8_t protocol = getPrinterSettings().meshProtocol;
    if (protocol == MESH_NONE)
    {
        disconnectMesh();
        meshSetStatus("disabled");
        return;
    }
    active = protocol == MESH_MESHCORE ? static_cast<MeshClient *>(&meshCore) : &meshtastic;
    retryDelay = 15000;
    attempt(startup, startup ? 1 : 3);
}

void meshLoop()
{
    if (!active)
        return;
    if (meshIsConnected())
        active->loop();
    else if (ready)
    {
        ready = false;
        meshSetStatus("disconnected, retrying");
        retryAt = millis() + retryDelay;
    }
    else if (int32_t(millis() - retryAt) >= 0)
        attempt(false, 1);
}

bool sendMeshNotification(const char *message)
{
    return meshIsConnected() && active->sendMeshNotification(message);
}
