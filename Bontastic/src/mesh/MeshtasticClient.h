#pragma once

#include "MeshClient.h"

#include "NimBLEDevice.h"
#include "../protobufs/mesh.pb.h"
#include <atomic>
#include <map>
#include <string>

class MeshtasticClient : public MeshClient
{
public:
    bool configure(NimBLEClient *client, bool startup) override;
    void loop() override;
    bool sendMeshNotification(const char *message) override;

private:
    void decodeFromRadioPacket(const std::string &packet);
    void drainFromRadio();
    bool writeWantConfig();

    const char *targetService = "6ba1b218-15a8-461f-9fa8-5dcae273eafd";
    const char *uuidFromRadio = "2c55e69e-4993-11ed-b878-0242ac120002";
    const char *uuidToRadio = "f75c76d2-129e-4dad-a1dd-7866124401e7";
    const char *uuidFromNum = "ed9da18c-a800-4f66-a670-aa7547e34453";

    NimBLEClient *bleClient = nullptr;
    NimBLERemoteCharacteristic *fromRadio = nullptr;
    NimBLERemoteCharacteristic *toRadio = nullptr;
    NimBLERemoteCharacteristic *fromNum = nullptr;

    std::map<uint32_t, std::string> nodeNames;
    std::map<std::string, int> channelIndices;

    uint32_t wantConfigId = 0;

    std::atomic<bool> fromRadioPending{false};
    bool configComplete = false;
};
