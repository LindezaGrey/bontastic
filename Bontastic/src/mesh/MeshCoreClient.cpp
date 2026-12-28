#include "MeshCoreClient.h"

#include "../printer/PrintHelpers.h"
#include "../printer/PrinterControl.h"
#include "../printer/MeshtasticBLELogger.h"
#include <stdio.h>

bool MeshCoreClient::writeFrame(const uint8_t *data, size_t len)
{
    if (!bleClient->isConnected() || !rxChar)
    {
        return false;
    }
    if (!rxChar->writeValue(const_cast<uint8_t *>(data), len, true))
    {
        bleLog("MeshCore write failed");
        return false;
    }
    return true;
}

bool MeshCoreClient::sendCommandAwait(const uint8_t *cmd, size_t len, uint8_t expectType, unsigned long timeoutMs)
{
    drainIncoming();
    if (!writeFrame(cmd, len))
    {
        return false;
    }
    response = -1;
    unsigned long start = millis();
    while (bleClient->isConnected() && millis() - start < timeoutMs)
    {
        drainIncoming();
        if (response == expectType || (expectType == PKT_OK && response == PKT_MSG_SENT))
            return true;
        if (response == PKT_ERROR)
            return false;
        delay(10);
    }
    bleLogf("MeshCore cmd 0x%02x timeout", cmd[0]);
    return false;
}

void MeshCoreClient::queueFrame(const uint8_t *data, size_t len)
{
    std::lock_guard<std::mutex> lock(queueMutex);
    if (frameQueue.size() >= maxQueuedFrames)
    {
        frameQueue.pop_front();
    }
    frameQueue.emplace_back(reinterpret_cast<const char *>(data), len);
}

void MeshCoreClient::drainIncoming()
{
    for (;;)
    {
        std::string frame;
        {
            std::lock_guard<std::mutex> lock(queueMutex);
            if (frameQueue.empty())
                return;
            frame = std::move(frameQueue.front());
            frameQueue.pop_front();
        }
        handleFrame(reinterpret_cast<const uint8_t *>(frame.data()), frame.size());
    }
}

void MeshCoreClient::fetchChannels(uint8_t count)
{
    for (uint8_t i = 0; i < count; ++i)
    {
        uint8_t cmd[2] = {CMD_GET_CHANNEL, i};
        if (!sendCommandAwait(cmd, sizeof(cmd), PKT_CHANNEL_INFO, 2000))
            break;
    }

    bleLogf("MeshCore channels fetched: %d", channelNames.size());
}

int MeshCoreClient::findChannelIndex(const char *name) const
{
    for (size_t i = 0; i < channelNames.size(); ++i)
    {
        if (channelNames[i] == name)
        {
            return (int)i;
        }
    }
    return -1;
}

const char *MeshCoreClient::channelName(uint8_t idx) const
{
    return idx < channelNames.size() ? channelNames[idx].c_str() : "?";
}

bool MeshCoreClient::configure(NimBLEClient *client, bool)
{
    bleClient = client;
    pollPending = false;
    msgWaiting = false;
    pollIntervalMs = basePollIntervalMs;
    channelNames.clear();
    maxChannels = 8;
    {
        std::lock_guard<std::mutex> lock(queueMutex);
        frameQueue.clear();
    }
    NimBLERemoteService *service = client->getService(rxServiceUUID);
    if (!service)
    {
        meshSetStatus("MeshCore service not found");
        return false;
    }

    rxChar = service->getCharacteristic(rxCharUUID);
    txChar = service->getCharacteristic(txCharUUID);
    if (!rxChar || !txChar)
    {
        bleLog("MeshCore characteristics missing");
        meshSetStatus("error: characteristics missing");
        return false;
    }

    auto notifyCb = [this](NimBLERemoteCharacteristic *characteristic, uint8_t *data, size_t len, bool isNotify)
    {
        if (isNotify && len > 0)
        {
            queueFrame(data, len);
        }
    };
    if (!txChar->subscribe(true, notifyCb, true))
    {
        meshSetStatus("subscription failed");
        return false;
    }

    uint8_t appStart[9 + 9] = {CMD_APP_START, 0, 0, 0, 0, 0, 0, 0};
    strcpy((char *)&appStart[8], "Bontastic");
    uint8_t query[2] = {CMD_DEVICE_QUERY, 0x03};
    if (!sendCommandAwait(appStart, sizeof(appStart), PKT_SELF_INFO, 3000) ||
        !sendCommandAwait(query, sizeof(query), PKT_DEVICE_INFO, 3000))
    {
        meshSetStatus("handshake failed");
        return false;
    }
    fetchChannels(maxChannels);

    time_t now = time(nullptr);
    if (now > 100000000)
    {
        uint8_t setTime[5] = {CMD_SET_DEVICE_TIME,
                              (uint8_t)(now & 0xFF), (uint8_t)((now >> 8) & 0xFF),
                              (uint8_t)((now >> 16) & 0xFF), (uint8_t)((now >> 24) & 0xFF)};
        sendCommandAwait(setTime, sizeof(setTime), PKT_OK, 3000);
    }

    bleLog("MeshCore ready");
    msgWaiting = true;
    return true;
}

void MeshCoreClient::handleFrame(const uint8_t *data, size_t len)
{
    pollIntervalMs = basePollIntervalMs;

    uint8_t type = data[0];

    if (type == PKT_CHANNEL_MSG_RECV || type == PKT_CHANNEL_MSG_RECV_V3 ||
        type == PKT_CONTACT_MSG_RECV || type == PKT_CONTACT_MSG_RECV_V3)
    {
        pollPending = false;
        msgWaiting = true;
    }
    switch (type)
    {
    case PKT_ERROR:
    case PKT_OK:
    case PKT_MSG_SENT:
    case PKT_SELF_INFO:
        response = type;
        [[fallthrough]];
    case PKT_NO_MORE_MSGS:
        pollPending = false;
        break;

    case PKT_DEVICE_INFO:
        if (len >= 4 && data[1] >= 3)
        {
            maxChannels = std::min<uint8_t>(data[3], 64);
            bleLogf("MeshCore device: maxChannels=%u", maxChannels);
        }
        response = type;
        break;

    case PKT_CHANNEL_INFO:
        if (len >= 34 && data[1] < maxChannels)
        {
            std::string name((const char *)&data[2], strnlen((const char *)&data[2], 32));
            if (channelNames.size() <= data[1])
            {
                channelNames.resize(data[1] + 1);
            }
            channelNames[data[1]] = name;
            bleLogf("MeshCore channel %u: %s", data[1], name.c_str());
        }
        response = type;
        break;

    case PKT_CHANNEL_MSG_RECV:
        bleLogf("MeshCore frame 0x%02X (ch msg, len=%u)", type, (unsigned)len);
        handleChannelMsg(data, len, false);
        break;

    case PKT_CHANNEL_MSG_RECV_V3:
        bleLogf("MeshCore frame 0x%02X (ch msg v3, len=%u)", type, (unsigned)len);
        handleChannelMsg(data, len, true);
        break;

    case PKT_CONTACT_MSG_RECV:
        handleContactMsg(data, len, false);
        break;

    case PKT_CONTACT_MSG_RECV_V3:
        handleContactMsg(data, len, true);
        break;

    case PKT_MSG_WAITING:
        msgWaiting = true;
        break;

    case PKT_LOG_DATA:
    case PKT_ADVERT:
    case PKT_ACK:
    case PKT_CURR_TIME:
    case PKT_BATT:
        break;
    default:
        bleLogf("MeshCore unhandled frame 0x%02X (len=%u)", type, (unsigned)len);
        break;
    }
}

bool MeshCoreClient::isDuplicate(uint32_t hash)
{
    for (size_t i = 0; i < dedupSize; ++i)
    {
        if (dedup[i] == hash && hash != 0)
        {
            return true;
        }
    }
    dedup[dedupNext] = hash;
    dedupNext = (dedupNext + 1) % dedupSize;
    return false;
}

static uint32_t fingerprint(uint32_t ts, uint8_t a, uint8_t b, const char *text, size_t len)
{
    uint32_t h = 2166136261u;
    auto mix = [&h](uint8_t byte)
    {
        h ^= byte;
        h *= 16777619u;
    };
    for (int i = 0; i < 4; ++i)
    {
        mix((uint8_t)(ts >> (i * 8)));
    }
    mix(a);
    mix(b);
    for (size_t i = 0; i < len; ++i)
    {
        mix((uint8_t)text[i]);
    }
    return h;
}

void MeshCoreClient::handleChannelMsg(const uint8_t *data, size_t len, bool v3)
{
    size_t ofs = v3 ? 4 : 1;
    if (len <= ofs + 7)
    {
        bleLogf("MeshCore ch msg too short (len=%u v3=%d)", (unsigned)len, v3);
        return;
    }

    uint8_t chIdx = data[ofs];

    uint32_t ts;
    memcpy(&ts, &data[ofs + 3], 4);
    const char *text = (const char *)&data[ofs + 7];
    size_t textLen = len - (ofs + 7);

    std::string textStr(text, textLen);
    std::string sender = channelName(chIdx);
    size_t sep = textStr.find(": ");
    if (sep != std::string::npos && sep < 33)
    {
        sender = textStr.substr(0, sep);
        textStr = textStr.substr(sep + 2);
    }

    uint32_t fp = fingerprint(ts, chIdx, data[ofs + 2], text, textLen);
    if (isDuplicate(fp))
    {
        bleLogf("MeshCore duplicate suppressed: ch=%u ts=%u", chIdx, (unsigned)ts);
        return;
    }

    printTextMessage((const uint8_t *)textStr.data(), textStr.size(), sender.c_str(), ts,
                     channelName(chIdx));
}

void MeshCoreClient::handleContactMsg(const uint8_t *data, size_t len, bool v3)
{
    size_t ofs = v3 ? 4 : 1;
    if (len < ofs + 13)
        return;

    char sender[8];
    snprintf(sender, sizeof(sender), "%02X%02X%02X", data[ofs], data[ofs + 1], data[ofs + 2]);

    size_t p = ofs + 6;

    uint8_t txtType = data[p + 1];
    p += 2;
    uint32_t ts;
    memcpy(&ts, &data[p], 4);
    p += 4;
    if (txtType == 2)
    {
        p += 4;
    }
    if (p >= len)
        return;

    uint32_t fp = fingerprint(ts, 0xff, txtType, (const char *)&data[ofs], 6);
    fp = fingerprint(fp, 0xff, txtType, (const char *)&data[p], len - p);
    if (isDuplicate(fp))
    {
        bleLogf("MeshCore duplicate suppressed: contact ts=%u", (unsigned)ts);
        return;
    }

    printTextMessage(&data[p], len - p, sender, ts);
}

void MeshCoreClient::startPolling()
{
    uint8_t cmd[1] = {CMD_SYNC_NEXT_MESSAGE};
    if (!writeFrame(cmd, sizeof(cmd)))
    {
        return;
    }
    pollPending = true;

    awaitingSince = millis();
}

void MeshCoreClient::loop()
{
    drainIncoming();

    if (!pollPending && (msgWaiting || millis() - lastPollMs >= pollIntervalMs))
    {
        msgWaiting = false;
        lastPollMs = millis();
        startPolling();
    }

    if (pollPending && millis() - awaitingSince > responseTimeoutMs)
    {
        pollPending = false;
        pollIntervalMs = std::min(pollIntervalMs * 2, maxPollIntervalMs);
        bleLogf("MeshCore poll timeout (next in %lus)", (unsigned long)(pollIntervalMs / 1000));
        lastPollMs = millis();
    }
}

bool MeshCoreClient::sendMeshNotification(const char *message)
{
    int chIdx = findChannelIndex("bontastic");
    if (chIdx < 0)
        chIdx = findChannelIndex("Bontastic");
    if (chIdx < 0)
        chIdx = 0;

    uint32_t ts = time(nullptr);
    if (ts == 0)
        ts = millis() / 1000;

    size_t msgLen = strlen(message);
    if (msgLen > 133)
        msgLen = 133;

    uint8_t frame[7 + 134];
    size_t i = 0;
    frame[i++] = CMD_SEND_CHANNEL_TXT_MSG;
    frame[i++] = 0x00;
    frame[i++] = (uint8_t)chIdx;
    memcpy(&frame[i], &ts, 4);
    i += 4;
    memcpy(&frame[i], message, msgLen);
    i += msgLen;

    bleLogf("MeshCore send to channel %d: %s", chIdx, message);
    return sendCommandAwait(frame, i, PKT_OK, 3000);
}
