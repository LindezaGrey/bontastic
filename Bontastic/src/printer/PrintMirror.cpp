#include "PrintMirror.h"
#include "PrinterControl.h"
#include <NimBLEDevice.h>
#include <atomic>

static NimBLECharacteristic *paper;
static std::atomic<uint16_t> viewer{BLE_HS_CONN_HANDLE_NONE};

class PaperCallbacks : public NimBLECharacteristicCallbacks
{
    void onSubscribe(NimBLECharacteristic *, NimBLEConnInfo &info, uint16_t flags) override
    {
        viewer = flags & 1 ? info.getConnHandle() : BLE_HS_CONN_HANDLE_NONE;
    }
};

void setupPrintMirror(NimBLEService *service)
{
    static PaperCallbacks callbacks;
    paper = service->createCharacteristic("5a1a0027-8f19-4a86-9a9e-7b4f7f9b0002", NIMBLE_PROPERTY::NOTIFY);
    paper->setCallbacks(&callbacks);
}

void disconnectPrintMirror()
{
    viewer = BLE_HS_CONN_HANDLE_NONE;
}

void mirrorPrint(Paper type, const std::string &body)
{
    uint16_t handle = viewer.load();
    if (handle == BLE_HS_CONN_HANDLE_NONE)
        return;

    const auto &s = getPrinterSettings();
    std::string job{char(type), char(s.lineHeight), char(s.font), char(s.size), char(s.justify),
                    char(s.decorations | (s.flip180 ? 16 : 0))};
    job += body;

    static uint8_t sequence = 0;
    uint8_t packet[512] = {++sequence, 0, 0, uint8_t(job.size()), uint8_t(job.size() >> 8)};
    size_t mtu = NimBLEDevice::getServer()->getPeerMTU(handle);
    if (mtu < 23)
        return;
    size_t capacity = std::min(sizeof(packet), mtu - 3) - 5;
    for (size_t offset = 0; offset < job.size(); offset += capacity)
    {
        size_t count = std::min(capacity, job.size() - offset);
        packet[1] = offset;
        packet[2] = offset >> 8;
        memcpy(packet + 5, job.data() + offset, count);
        if (viewer.load() != handle || !paper->notify(packet, count + 5, handle))
            break;
    }
}
