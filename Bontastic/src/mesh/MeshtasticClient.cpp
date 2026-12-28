#include "MeshtasticClient.h"

#include "../printer/PrintHelpers.h"
#include "../printer/PrinterControl.h"
#include "../printer/MeshtasticBLELogger.h"
#include "../protobufs/portnums.pb.h"
#include "../nanopb/pb.h"
#include "../nanopb/pb_decode.h"
#include "../nanopb/pb_encode.h"

bool MeshtasticClient::configure(NimBLEClient *client, bool startup)
{
    bleClient = client;
    nodeNames.clear();
    channelIndices.clear();
    fromRadioPending = false;
    configComplete = false;
    NimBLERemoteService *deviceInfo = startup ? client->getService("180a") : nullptr;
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

    if (!fromRadio || !toRadio || !fromNum || !writeWantConfig())
    {
        meshSetStatus("configuration failed");
        return false;
    }

    unsigned long start = millis();
    while (client->isConnected() && !configComplete && millis() - start < 30000)
    {
        drainFromRadio();
        delay(100);
    }
    if (!configComplete)
    {
        meshSetStatus("handshake timeout");
        return false;
    }
    auto notify = [this](NimBLERemoteCharacteristic *, uint8_t *, size_t, bool isNotify)
    {
        if (isNotify)
            fromRadioPending = true;
    };
    if (!fromNum->subscribe(true, notify, true))
    {
        meshSetStatus("subscription failed");
        return false;
    }
    fromRadioPending = true;
    return true;
}

bool MeshtasticClient::writeWantConfig()
{
    wantConfigId = millis() | 1;
    meshtastic_ToRadio req = meshtastic_ToRadio_init_zero;
    req.which_payload_variant = meshtastic_ToRadio_want_config_id_tag;
    req.want_config_id = wantConfigId;

    uint8_t buffer[16];
    pb_ostream_t ostream = pb_ostream_from_buffer(buffer, sizeof(buffer));
    if (!pb_encode(&ostream, meshtastic_ToRadio_fields, &req))
    {
        bleLog("Start config encode failed");
        return false;
    }

    bleLog("Request config");
    if (!toRadio->writeValue(buffer, ostream.bytes_written, true))
    {
        bleLog("Start config failed");
        return false;
    }
    return true;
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
                const char *channel = nullptr;
                if (msg.packet.to == 0xFFFFFFFF)
                {
                    channel = "Public";
                    for (const auto &[name, index] : channelIndices)
                        if (index == msg.packet.channel)
                            channel = name.c_str();
                }
                printTextMessage(d.payload.bytes, d.payload.size, senderName.c_str(), msg.packet.rx_time, channel);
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
    for (int i = 0; i < 32 && bleClient->isConnected(); ++i)
    {
        std::string packet = fromRadio->readValue();
        if (packet.empty())
        {
            return;
        }
        bleLogf("FromRadio bytes=%u", (unsigned)packet.size());
        decodeFromRadioPacket(packet);
    }
    fromRadioPending = true;
}

void MeshtasticClient::loop()
{
    if (fromRadioPending.exchange(false))
        drainFromRadio();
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
    p->to = 0xFFFFFFFF;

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
