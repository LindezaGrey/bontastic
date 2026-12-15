#include "MeshClient.h"
#include "../printer/PrinterControl.h"

#include "MeshtasticClient.h"
#include "MeshCoreClient.h"

static MeshClient *activeClient = nullptr;

MeshClient *meshCreateClient()
{
    if (getPrinterSettings().meshProtocol == MESH_MESHCORE)
    {
        return new MeshCoreClient();
    }
    return new MeshtasticClient();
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
