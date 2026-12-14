#pragma once

#include <stddef.h>
#include <stdint.h>

class NimBLECharacteristic;

enum MeshProtocol : uint8_t
{
    MESH_MESHTASTIC = 0,
    MESH_MESHCORE = 1,
    MESH_NONE = 2,
};

// Protocol-agnostic interface for the mesh link.
// Implementations own their BLE client, wire protocol and message decoding.
// Printing (PrintHelpers) is called directly by implementations.
class MeshClient
{
public:
    virtual ~MeshClient() {}

    // Human-readable protocol name ("Meshtastic", "MeshCore").
    virtual const char *protocolName() const = 0;

    // Blocking setup: scan for the node, connect, secure, subscribe.
    // Called once from setup(); must be safe to fail (return false) so
    // the printer still works without a mesh link.
    virtual bool connect() = 0;

    // Periodic work: receive polling, reconnect attempts, etc.
    virtual void loop() = 0;

    virtual bool isConnected() const = 0;

    // Broadcast a text message on the mesh (e.g. "Alert no paper!").
    virtual bool sendMeshNotification(const char *message) = 0;
};

// Active client management (implemented in MeshClient.cpp)
MeshClient *meshCreateClient();          // per getPrinterSettings().meshProtocol
void meshSetClient(MeshClient *client);  // takes ownership
// Drop the active client (disconnecting its BLE link) and connect a new one
// per the current meshProtocol setting. Safe to call at runtime. Call from
// loop() context, NOT from a BLE callback (connect() blocks).
void meshRecreateClient();
// Drop the active client without reconnecting (mesh status -> "disconnected").
void meshDisconnectClient();
MeshClient *meshGetClient();
bool meshIsConnected();

// Human-readable mesh link status ("connected", "disconnected, retrying",
// "scan: no node found", ...). Registered status characteristic notifies on
// change; web UI can read it for error retrieval.
void meshStatusAttachCharacteristic(NimBLECharacteristic *characteristic);
void meshSetStatus(const char *status);
const char *meshGetStatus();

// Last BLE scan results as a JSON array
// ([{"name":"..","addr":"..","mc":true/false}]); "mc" = advertises the
// MeshCore serial service. Used by the web UI device dropdown.
const char *meshScanResults();
void meshSetScanResults(const char *json);
bool sendMeshNotification(const char *message); // dispatches to active client
