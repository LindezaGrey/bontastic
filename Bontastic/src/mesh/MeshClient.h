#pragma once

#include <NimBLEDevice.h>

enum MeshProtocol : uint8_t
{
    MESH_MESHTASTIC,
    MESH_MESHCORE,
    MESH_NONE
};

class MeshClient
{
public:
    virtual bool configure(NimBLEClient *client, bool startup) = 0;
    virtual void loop() = 0;
    virtual bool sendMeshNotification(const char *message) = 0;
};

void meshAttach(NimBLECharacteristic *status, NimBLECharacteristic *results);
void meshSetStatus(const char *status);
void scanMesh();
void connectMesh(bool startup);
void disconnectMesh();
void meshLoop();
bool meshIsConnected();
bool sendMeshNotification(const char *message);
