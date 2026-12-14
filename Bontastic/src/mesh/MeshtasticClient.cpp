#include "MeshtasticClient.h"

#include "../printer/PrintHelpers.h"
#include "../printer/PrinterControl.h"
#include "../printer/MeshtasticBLELogger.h"
#include "../protobufs/portnums.pb.h"
#include "../nanopb/pb.h"
#include "../nanopb/pb_decode.h"
#include "../nanopb/pb_encode.h"

class MeshtasticCallbacks : public NimBLEClientCallbacks
{
    void onConnect(NimBLEClient *) override
    {
        MeshtasticClient::s_connected = true;
        bleLog("Meshtastic connected");
    }

    void onDisconnect(NimBLEClient *, int) override
    {
        MeshtasticClient::s_connected = false;
        bleLog("Meshtastic disconnected");
    }

    void onPassKeyEntry(NimBLEConnInfo &info) override
    {
        bleLog("Passkey requested");
        uint32_t passkey = atoi(getPrinterSettings().meshPin);
        NimBLEDevice::injectPassKey(info, passkey);
    }

    void onAuthenticationComplete(NimBLEConnInfo &) override
    {
        bleLog("Bonded");
    }
};

static MeshtasticCallbacks meshtasticCallbacks;

volatile bool MeshtasticClient::s_connected = false;

MeshtasticClient::MeshtasticClient() {}

MeshtasticClient::~MeshtasticClient()
{
    if (bleClient)
    {
        NimBLEDevice::deleteClient(bleClient);
        bleClient = nullptr;
    }
    fromRadio = nullptr;
    toRadio = nullptr;
    fromNum = nullptr;
    s_connected = false;
}

bool MeshtasticClient::isConnected() const
{
    return s_connected && fromRadio != nullptr;
}

bool MeshtasticClient::connect()
{
    // Make re-entrant: clean up any previous (possibly half-connected) attempt
    if (bleClient)
    {
        NimBLEDevice::deleteClient(bleClient);
        bleClient = nullptr;
    }
    fromRadio = nullptr;
    toRadio = nullptr;
    fromNum = nullptr;
    configComplete = false;
    fromRadioPending = false;
    s_connected = false;

    meshSetStatus("scanning");
    NimBLEDevice::setSecurityAuth(false, false, false); // Meshtastic's pairing profile

    NimBLEScan *scan = NimBLEDevice::getScan();
    scan->setActiveScan(true);
    NimBLEScanResults results = scan->getResults(5 * 1000, false);
    bleLog("Scan completed");

    const NimBLEAdvertisedDevice *targetDevice = nullptr;
    const char *targetName = getPrinterSettings().meshName;
    bleLogf("Scan: %d devices found", results.getCount());
    for (int i = 0; i < results.getCount(); ++i)
    {
        const NimBLEAdvertisedDevice *device = results.getDevice(i);
        std::string name = device->getName();
        bleLogf("  [%d] %s '%s'", i, device->getAddress().toString().c_str(), name.c_str());
    }
    for (int i = 0; i < results.getCount(); ++i)
    {
        const NimBLEAdvertisedDevice *device = results.getDevice(i);
        std::string name = device->getName();
        if (name == targetName)
        {
            targetDevice = device;
            bleLogf("Target %s %s", device->getAddress().toString().c_str(), name.c_str());
            break;
        }
    }

    if (!targetDevice)
    {
        bleLogf("Target '%s' not found", targetName);
        meshSetStatus("scan: node not found");
        return false;
    }

    bleClient = NimBLEDevice::createClient();
    NimBLEClient *client = bleClient;
    if (!client)
    {
        bleLog("Client create failed");
        meshSetStatus("error: client create failed");
        return false;
    }

    client->setClientCallbacks(&meshtasticCallbacks, false);
    bleLog("Connecting");
    if (!client->connect(targetDevice))
    {
        bleLog("Connect failed");
        NimBLEDevice::deleteClient(client);
        bleClient = nullptr; // already freed; avoid double-delete in destructor
        meshSetStatus("connect failed");
        return false;
    }
    s_connected = true;

    NimBLERemoteService *deviceInfo = client->getService("180a");
    if (deviceInfo)
    {
        bleLog("DeviceInformationService");
        auto printChar = [&](const char *name, const char *uuid)
        {
            NimBLERemoteCharacteristic *c = deviceInfo->getCharacteristic(uuid);
            if (!c)
            {
                return;
            }
            std::string v = c->readValue();
            printInfo(name, v.c_str());
        };
        printChar("Manufacturer", "2a29");
        printChar("Model", "2a24");
        printChar("Serial", "2a25");
        printChar("HW", "2a27");
        printChar("FW", "2a26");
        printChar("SW", "2a28");
    }

    bleLog("Securing");
    if (!client->secureConnection())
    {
        bleLog("Secure start failed");
    }

    NimBLERemoteService *service = client->getService(targetService);
    if (!service)
    {
        bleLog("Service not found");
        meshSetStatus("error: mesh service missing");
        return false;
    }

    bleLogf("Service %s", targetService);

    fromRadio = service->getCharacteristic(uuidFromRadio);
    toRadio = service->getCharacteristic(uuidToRadio);
    fromNum = service->getCharacteristic(uuidFromNum);

    writeWantConfig();

    bleLog("Reading FromRadio");
    unsigned long startConfig = millis();
    while (!configComplete && millis() - startConfig < 10000)
    {
        drainFromRadio();
        delay(100);
    }

    auto notifyCb = [this](NimBLERemoteCharacteristic *characteristic, uint8_t *, size_t, bool isNotify)
    {
        if (!isNotify)
        {
            return;
        }
        if (fromRadioPending)
        {
            return; // already pending; drain() reads everything anyway
        }
        fromRadioPending = true;
        bleLog("FromNum notify");
    };

    if (!fromNum->subscribe(true, notifyCb, true))
    {
        bleLog("FromNum subscribe failed");
    }

    if (configComplete)
    {
        meshSetStatus("connected");
        retryMs = baseRetryMs;
    }
    else
    {
        meshSetStatus("handshake timeout");
    }
    return configComplete;
}

void MeshtasticClient::writeWantConfig()
{
    wantConfigId = millis() & 0xFFFF;

    meshtastic_ToRadio req = meshtastic_ToRadio_init_zero;
    req.which_payload_variant = meshtastic_ToRadio_want_config_id_tag;
    req.want_config_id = wantConfigId++;

    uint8_t buffer[16];
    pb_ostream_t ostream = pb_ostream_from_buffer(buffer, sizeof(buffer));
    if (!pb_encode(&ostream, meshtastic_ToRadio_fields, &req))
    {
        bleLog("Start config encode failed");
        return;
    }

    bleLog("Request config");
    if (!toRadio->writeValue(buffer, ostream.bytes_written, true))
    {
        bleLog("Start config failed");
    }
}

void MeshtasticClient::decodeFromRadioPacket(const std::string &packet)
{
    meshtastic_FromRadio msg = meshtastic_FromRadio_init_zero;
    pb_istream_t stream = pb_istream_from_buffer(reinterpret_cast<const uint8_t *>(packet.data()), packet.size());
    if (!pb_decode(&stream, meshtastic_FromRadio_fields, &msg))
    {
        bleLog("FromRadio decode failed");
        return;
    }

    if (msg.which_payload_variant == meshtastic_FromRadio_packet_tag)
    {
        const meshtastic_Data &d = msg.packet.decoded;
        bleLogf("FromRadio port=%u len=%u", (unsigned)d.portnum, (unsigned)d.payload.size);

        switch (d.portnum)
        {
        case meshtastic_PortNum_TEXT_MESSAGE_APP:
            if (d.payload.size > 0)
            {
                std::string senderName = "Unknown";
                if (nodeNames.count(msg.packet.from))
                {
                    senderName = nodeNames[msg.packet.from];
                }
                else
                {
                    char buf[16];
                    snprintf(buf, sizeof(buf), "!%08x", msg.packet.from);
                    senderName = buf;
                }
                printTextMessage(d.payload.bytes, d.payload.size, senderName.c_str(), msg.packet.rx_time);
            }
            break;

        case meshtastic_PortNum_POSITION_APP:
        {
            meshtastic_Position position = meshtastic_Position_init_zero;
            pb_istream_t ps = pb_istream_from_buffer(d.payload.bytes, d.payload.size);
            if (pb_decode(&ps, meshtastic_Position_fields, &position))
            {
                printPosition(position.latitude_i / 1e7, position.longitude_i / 1e7, position.altitude);
            }
            else
            {
                bleLog("POS decode fail");
            }
            break;
        }

        case meshtastic_PortNum_NODEINFO_APP:
        {
            meshtastic_User user = meshtastic_User_init_zero;
            pb_istream_t ns = pb_istream_from_buffer(d.payload.bytes, d.payload.size);
            if (pb_decode(&ns, meshtastic_User_fields, &user))
            {
                nodeNames[msg.packet.from] = user.long_name;
            }
            else
            {
                bleLog("NODE decode fail");
            }
            break;
        }

        default:
            printBinaryPayload(d.payload.bytes, d.payload.size);
            break;
        }
    }
    else if (msg.which_payload_variant == meshtastic_FromRadio_channel_tag)
    {
        const meshtastic_Channel &c = msg.channel;
        if (c.settings.name[0] != 0)
        {
            channelIndices[c.settings.name] = c.index;
            bleLogf("Channel %s index %d", c.settings.name, c.index);
        }
    }
    else if (msg.which_payload_variant == meshtastic_FromRadio_config_complete_id_tag)
    {
        if (msg.config_complete_id == wantConfigId)
        {
            configComplete = true;
            bleLog("Config complete");
        }
    }
}

void MeshtasticClient::drainFromRadio()
{
    while (true)
    {
        std::string packet = fromRadio->readValue();
        if (packet.empty())
        {
            break;
        }
        bleLogf("FromRadio bytes=%u", (unsigned)packet.size());
        decodeFromRadioPacket(packet);
    }
}

void MeshtasticClient::loop()
{
    if (!isConnected())
    {
        fromRadioPending = false;
        // Link recovery: retry with exponential backoff (baseRetryMs..maxRetryMs)
        if (millis() - lastAttemptMs >= retryMs)
        {
            lastAttemptMs = millis();
            retryMs = min(retryMs * 2, maxRetryMs);
            bleLogf("Meshtastic reconnect attempt (next in %lus)", (unsigned long)(retryMs / 1000));
            meshSetStatus("disconnected, retrying");
            connect();
        }
        return;
    }
    if (fromRadioPending)
    {
        fromRadioPending = false;
        drainFromRadio();
    }
}

bool MeshtasticClient::sendMeshNotification(const char *message)
{
    if (!toRadio)
    {
        bleLog("Cannot send notification: toRadio not set");
        return false;
    }

    meshtastic_ToRadio req = meshtastic_ToRadio_init_zero;
    req.which_payload_variant = meshtastic_ToRadio_packet_tag;

    meshtastic_MeshPacket *p = &req.packet;
    p->which_payload_variant = meshtastic_MeshPacket_decoded_tag;
    p->to = 0xFFFFFFFF; // Broadcast

    static uint32_t packetId = 0;
    if (packetId == 0)
        packetId = millis();
    p->id = ++packetId;

    int channelIndex = 0;

    bleLogf("Available channels: %d", channelIndices.size());
    for (auto const &[name, index] : channelIndices)
    {
        bleLogf(" - %s: %d", name.c_str(), index);
    }

    if (channelIndices.count("bontastic"))
    {
        channelIndex = channelIndices["bontastic"];
    }
    else if (channelIndices.count("Bontastic"))
    {
        channelIndex = channelIndices["Bontastic"];
    }

    bleLogf("Selected channel index: %d", channelIndex);
    p->channel = channelIndex;

    meshtastic_Data *d = &p->decoded;
    d->portnum = meshtastic_PortNum_TEXT_MESSAGE_APP;
    d->payload.size = strlen(message);
    if (d->payload.size > sizeof(d->payload.bytes))
    {
        d->payload.size = sizeof(d->payload.bytes);
    }
    memcpy(d->payload.bytes, message, d->payload.size);

    uint8_t buffer[256];
    pb_ostream_t ostream = pb_ostream_from_buffer(buffer, sizeof(buffer));
    if (!pb_encode(&ostream, meshtastic_ToRadio_fields, &req))
    {
        bleLog("Notification encode failed");
        return false;
    }

    bleLogf("Sending notification: %s", message);
    if (!toRadio->writeValue(buffer, ostream.bytes_written, true))
    {
        bleLog("Notification send failed");
        return false;
    }
    return true;
}
