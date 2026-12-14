#include "MeshClient.h"
#include "../printer/PrinterControl.h"
#include "../printer/MeshtasticBLELogger.h"

#include "MeshtasticClient.h"
#include "MeshCoreClient.h"

static MeshClient *activeClient = nullptr;

MeshClient *meshCreateClient()
{
    if (getPrinterSettings().meshProtocol == MESH_MESHCORE)
    {
        return new MeshCoreClient();
    }
    if (getPrinterSettings().meshProtocol == MESH_MESHTASTIC)
    {
        return new MeshtasticClient();
    }
    return nullptr; // MESH_NONE: no mesh link
}

void meshSetClient(MeshClient *client)
{
    delete activeClient;
    activeClient = client;
}

MeshClient *meshGetClient()
{
    return activeClient;
}

void meshRecreateClient()
{
    // Deleting the old client disconnects its BLE link (its destructor
    // deletes the NimBLEClient). A MESH_NONE setting yields nullptr, i.e. no
    // mesh link at all.
    meshSetClient(meshCreateClient());
    if (activeClient)
    {
        bleLogf("Mesh protocol: %s", activeClient->protocolName());
        if (!activeClient->connect())
        {
            bleLog("Mesh connect failed (continuing without mesh)");
        }
    }
    else
    {
        bleLog("Mesh link disabled");
    }
}

bool meshIsConnected()
{
    return activeClient && activeClient->isConnected();
}

bool sendMeshNotification(const char *message)
{
    if (!activeClient)
    {
        return false;
    }
    return activeClient->sendMeshNotification(message);
}
