#include "MeshCoreClient.h"

#include "../printer/PrintHelpers.h"
#include "../printer/PrinterControl.h"
#include "../printer/MeshtasticBLELogger.h"
#include <stdio.h>

class MeshCoreCallbacks : public NimBLEClientCallbacks
{
    void onConnect(NimBLEClient *) override
    {
        bleLog("MeshCore connected");
    }

    void onDisconnect(NimBLEClient *, int) override
    {
        MeshCoreClient::s_connected = false;
        bleLog("MeshCore disconnected");
    }

    void onPassKeyEntry(NimBLEConnInfo &info) override
    {
        bleLogf("Passkey requested (%s)", info.getAddress().toString().c_str());
        // NOTE: this is the Meshtastic pairing PIN field; the MeshCore PIN
        // (mcPin) must match the static passkey configured on the MeshCore
        // device, otherwise the peer rejects pairing and drops the link.
        uint32_t passkey = atoi(getPrinterSettings().mcPin);
        if (passkey == 0 || passkey > 999999)
        {
            passkey = 123456;
        }
        bleLogf("Injecting %d-digit passkey", (int)snprintf(nullptr, 0, "%u", passkey));
        NimBLEDevice::injectPassKey(info, passkey);
    }

    void onAuthenticationComplete(NimBLEConnInfo &info) override
    {
        bleLogf("Auth result: bonded=%d encrypted=%d authenticated=%d",
                info.isBonded(), info.isEncrypted(), info.isAuthenticated());
    }
};

static MeshCoreCallbacks meshCoreCallbacks;

volatile bool MeshCoreClient::s_connected = false;

MeshCoreClient::MeshCoreClient() {}

MeshCoreClient::~MeshCoreClient()
{
    if (bleClient)
    {
        NimBLEDevice::deleteClient(bleClient);
        bleClient = nullptr;
    }
    rxChar = nullptr;
    txChar = nullptr;
    connected = false;
    s_connected = false;
}

bool MeshCoreClient::isConnected() const
{
    return connected && s_connected && rxChar != nullptr;
}

bool MeshCoreClient::writeFrame(const uint8_t *data, size_t len)
{
    if (!rxChar)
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
    if (!writeFrame(cmd, len))
    {
        return false;
    }
    awaitingResponse = true;
    awaitingSince = millis();

    unsigned long deadline = millis() + timeoutMs;
    while (millis() < deadline)
    {
        drainIncoming();
        if (!awaitingResponse)
        {
            return true; // some response arrived; caller checks semantics
        }
        delay(10);
    }
    bleLogf("MeshCore cmd 0x%02x timeout", cmd[0]);
    awaitingResponse = false;
    return false;
}

void MeshCoreClient::queueFrame(const uint8_t *data, size_t len)
{
    if (frameQueue.size() >= maxQueuedFrames)
    {
        frameQueue.pop_front(); // drop oldest
    }
    frameQueue.emplace_back(reinterpret_cast<const char *>(data), len);
}

void MeshCoreClient::drainIncoming()
{
    while (!frameQueue.empty())
    {
        std::string frame = frameQueue.front();
        frameQueue.pop_front();
        handleFrame(reinterpret_cast<const uint8_t *>(frame.data()), frame.size());
    }
}

void MeshCoreClient::fetchChannels(uint8_t count)
{
    for (uint8_t i = 0; i < count; ++i)
    {
        uint8_t cmd[2] = {CMD_GET_CHANNEL, i};
        sendCommandAwait(cmd, sizeof(cmd), PKT_CHANNEL_INFO, 2000);
    }
    channelsFetched = true;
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

bool MeshCoreClient::connect()
{
    // Make re-entrant: clean up any previous (possibly half-connected) attempt
    if (bleClient)
    {
        NimBLEDevice::deleteClient(bleClient);
        bleClient = nullptr;
    }
    rxChar = nullptr;
    txChar = nullptr;
    connected = false;
    s_connected = false;
    pollPending = false;
    awaitingResponse = false;
    msgWaiting = false;

    // MeshCore firmware pairs with a static passkey (SC + MITM + bonding),
    // unlike the Meshtastic path, so tighten security before scanning.
    NimBLEDevice::setSecurityAuth(true, true, true);
    meshSetStatus("scanning");

    NimBLEScan *scan = NimBLEDevice::getScan();
    scan->setActiveScan(true);
    NimBLEScanResults results = scan->getResults(5 * 1000, false);
    bleLog("Scan completed");

    // Build the JSON scan list for the web UI device dropdown (all devices,
    // flagged with whether they advertise the MeshCore serial service)
    {
        std::string json = "[";
        for (int i = 0; i < results.getCount() && json.size() < 400; ++i)
        {
            const NimBLEAdvertisedDevice *device = results.getDevice(i);
            std::string name = device->getName();
            std::string esc;
            for (char ch : name)
            {
                if (ch == '"' || ch == '\\')
                {
                    esc += '\\';
                }
                esc += ch;
            }
            bool mc = device->haveServiceUUID() && device->isAdvertisingService(NimBLEUUID(rxServiceUUID));
            char buf[192];
            snprintf(buf, sizeof(buf), "%s{\"name\":\"%s\",\"addr\":\"%s\",\"mc\":%s}",
                     json.size() > 1 ? "," : "", esc.c_str(),
                     device->getAddress().toString().c_str(), mc ? "true" : "false");
            json += buf;
        }
        json += "]";
        meshSetScanResults(json.c_str());
    }

    const NimBLEAdvertisedDevice *targetDevice = nullptr;
    const char *targetName = getPrinterSettings().mcName; // MeshCore credentials (empty name = any MeshCore node)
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
        if (name.length() > 0 && targetName[0] != '\0' && name == targetName)
        {
            targetDevice = device;
            bleLogf("Target %s %s", device->getAddress().toString().c_str(), name.c_str());
            break;
        }
        if (device->haveServiceUUID() && device->isAdvertisingService(NimBLEUUID(rxServiceUUID)))
        {
            targetDevice = device;
            bleLogf("Target by service UUID %s", device->getAddress().toString().c_str());
            break;
        }
    }

    if (!targetDevice)
    {
        bleLogf("Target '%s' not found", targetName[0] ? targetName : "<any MeshCore node>");
        meshSetStatus("scan: node not found");
        return false;
    }

    bleClient = NimBLEDevice::createClient();
    NimBLEClient *client = bleClient;
    if (!client)
    {
        bleLog("Client create failed");
        return false;
    }

    client->setClientCallbacks(&meshCoreCallbacks, false);
    bleLog("Connecting");
    if (!client->connect(targetDevice))
    {
        bleLog("Connect failed");
        NimBLEDevice::deleteClient(client);
        bleClient = nullptr; // already freed; avoid double-delete in destructor
        meshSetStatus("connect failed");
        return false;
    }

    bleLog("Securing");
    if (!client->secureConnection())
    {
        bleLog("Secure start failed");
        // Retry once: a stale bond on the MeshCore node (e.g. from an earlier
        // attempt with different keys or a full bond table) can make the peer
        // reject or stall the first pairing attempt.
        if (client->isConnected())
        {
            bleLog("Retrying pairing");
            NimBLEDevice::deleteAllBonds();
            if (!client->secureConnection())
            {
                bleLog("Secure retry failed");
            }
        }
        else
        {
            bleLog("Peer dropped link during pairing (passkey mismatch or peer bond table full)");
        }
    }

    NimBLERemoteService *service = client->getService(rxServiceUUID);
    if (!service)
    {
        bleLog("MeshCore service not found");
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
            // Stash the frame; processing happens in loop()/drainIncoming()
            // so we never block inside the BLE stack.
            queueFrame(data, len);
        }
    };
    if (!txChar->subscribe(true, notifyCb, true))
    {
        bleLog("MeshCore TX subscribe failed");
        return false;
    }

    connected = true;
    s_connected = true;

    // --- Handshake (one command at a time, wait for each response) ---
    uint8_t appStart[9 + 9] = {CMD_APP_START, 0, 0, 0, 0, 0, 0, 0};
    strcpy((char *)&appStart[8], "Bontastic");
    sendCommandAwait(appStart, sizeof(appStart), PKT_SELF_INFO, 3000);

    uint8_t query[2] = {CMD_DEVICE_QUERY, 0x03};
    if (sendCommandAwait(query, sizeof(query), PKT_DEVICE_INFO, 3000))
    {
        // Response handled in handleFrame(); fetch channels with what we learned.
        fetchChannels(maxChannels);
    }

    // Set the device clock so printed timestamps make sense. If we don't
    // know real time (no NTP on this device), skip and use device RTC.
    time_t now = time(nullptr);
    if (now > 100000000) // after ~1973: a plausibly real clock
    {
        uint8_t setTime[5] = {CMD_SET_DEVICE_TIME,
                              (uint8_t)(now & 0xFF), (uint8_t)((now >> 8) & 0xFF),
                              (uint8_t)((now >> 16) & 0xFF), (uint8_t)((now >> 24) & 0xFF)};
        sendCommandAwait(setTime, sizeof(setTime), PKT_OK, 3000);
        deviceTimeSet = true;
    }

    bleLog("MeshCore ready");
    meshSetStatus("connected");
    retryMs = baseRetryMs;
    return true;
}

void MeshCoreClient::handleFrame(const uint8_t *data, size_t len)
{
    // Any traffic means the link works again; restore normal polling.
    pollIntervalMs = basePollIntervalMs;

    uint8_t type = data[0];

    switch (type)
    {
    case PKT_ERROR:
        sendFailed = true;
        [[fallthrough]];
    case PKT_OK:
    case PKT_MSG_SENT:
    case PKT_SELF_INFO:
    case PKT_NO_MORE_MSGS:
        awaitingResponse = false;
        pollPending = false;
        break;

    case PKT_DEVICE_INFO:
        if (len >= 4)
        {
            maxChannels = data[3];
            bleLogf("MeshCore device: maxChannels=%u", maxChannels);
        }
        awaitingResponse = false;
        break;

    case PKT_CHANNEL_INFO:
        if (len >= 34)
        {
            std::string name((const char *)&data[2], strnlen((const char *)&data[2], 32));
            if (channelNames.size() <= data[1])
            {
                channelNames.resize(data[1] + 1);
            }
            channelNames[data[1]] = name;
            bleLogf("MeshCore channel %u: %s", data[1], name.c_str());
        }
        awaitingResponse = false;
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

bool MeshCoreClient::isDuplicate(uint32_t hash) const
{
    for (size_t i = 0; i < dedupSize; ++i)
    {
        if (dedup[i] == hash && hash != 0)
        {
            return true;
        }
    }
    return false;
}

static uint32_t fingerprint(uint32_t ts, uint8_t a, uint8_t b, const char *text, size_t len)
{
    // FNV-1a over timestamp + source bytes + text start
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
    size_t n = len < 16 ? len : 16;
    for (size_t i = 0; i < n; ++i)
    {
        mix((uint8_t)text[i]);
    }
    return h;
}

void MeshCoreClient::handleChannelMsg(const uint8_t *data, size_t len, bool v3)
{
    // Standard: [0]=0x08, [1]=ch_idx, [2]=path, [3]=txt_type, [4..7]=ts, [8..]=text
    // V3:       [0]=0x11, [1]=snr, [2..3]=rsvd, [4]=ch_idx, [5]=path, [6]=txt_type, [7..10]=ts, [11..]=text
    size_t ofs = v3 ? 4 : 1;
    if (len < ofs + 7)
    {
        bleLogf("MeshCore ch msg too short (len=%u v3=%d)", (unsigned)len, v3);
        return;
    }

    uint8_t chIdx = data[ofs];
    // data[ofs+1] = path_len, data[ofs+2] = txt_type
    uint32_t ts;
    memcpy(&ts, &data[ofs + 3], 4);
    const char *text = (const char *)&data[ofs + 7];
    size_t textLen = len - (ofs + 7);
    bleLogf("MeshCore ch msg: ch=%u type=%u len=%u txt='%.*s'",
            chIdx, data[ofs + 2], (unsigned)textLen, (int)std::min(textLen, (size_t)48), text);

    // Group messages arrive as "<sender>: <msg>" (see BaseChatMesh::sendGroupMessage)
    std::string textStr(text, textLen);
    std::string sender = channelName(chIdx);
    size_t sep = textStr.find(": ");
    if (sep != std::string::npos && sep < 33)
    {
        sender = textStr.substr(0, sep);
        textStr = textStr.substr(sep + 2);
    }

    uint32_t fp = fingerprint(ts, chIdx, data[ofs + 2], textStr.data(), textStr.size());
    if (isDuplicate(fp))
    {
        bleLogf("MeshCore duplicate suppressed: ch=%u ts=%u", chIdx, (unsigned)ts);
        return;
    }
    dedup[dedupNext] = fp;
    dedupNext = (dedupNext + 1) % dedupSize;

    printTextMessage((const uint8_t *)textStr.data(), textStr.size(), sender.c_str(), ts,
                     channelName(chIdx));
}

void MeshCoreClient::handleContactMsg(const uint8_t *data, size_t len, bool v3)
{
    size_t ofs = v3 ? 4 : 1;
    if (len < ofs + 14)
        return;

    // pubkey prefix (6 bytes) -> short sender id like "A1B2"
    char sender[8];
    snprintf(sender, sizeof(sender), "%02X%02X%02X", data[ofs + 1], data[ofs + 2], data[ofs + 3]);

    size_t p = ofs + 6;
    uint8_t pathLen = data[p];
    uint8_t txtType = data[p + 1];
    p += 2;
    uint32_t ts;
    memcpy(&ts, &data[p], 4);
    p += 4;
    if (txtType == 2)
    {
        p += 4; // skip signature
    }
    if (p >= len || pathLen == 0xFF)
    {
        // still fine; pathLen only informational here
    }
    if (p > len)
        return;

    uint32_t fp = fingerprint(ts, data[ofs + 1], data[ofs + 2], (const char *)&data[p], len - p);
    if (isDuplicate(fp))
    {
        bleLogf("MeshCore duplicate suppressed: contact ts=%u", (unsigned)ts);
        return;
    }
    dedup[dedupNext] = fp;
    dedupNext = (dedupNext + 1) % dedupSize;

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
    awaitingResponse = true;
    awaitingSince = millis();
}

void MeshCoreClient::loop()
{
    if (!isConnected())
    {
        // Link recovery: retry with exponential backoff (baseRetryMs..maxRetryMs)
        if (millis() - lastAttemptMs >= retryMs)
        {
            lastAttemptMs = millis();
            retryMs = min(retryMs * 2, maxRetryMs);
            bleLogf("MeshCore reconnect attempt (next in %lus)", (unsigned long)(retryMs / 1000));
            meshSetStatus("disconnected, retrying");
            connect();
        }
        return;
    }

    drainIncoming();

    // Pull queued messages: poll when the device said something is waiting,
    // or on a regular slow timer (device may not always push MSG_WAITING).
    if (!pollPending && (msgWaiting || millis() - lastPollMs >= pollIntervalMs))
    {
        msgWaiting = false;
        lastPollMs = millis();
        startPolling();
    }
    // note: poll interval itself is reset in handleFrame() on any traffic

    // Reap a timed-out poll (e.g. a frame was lost). Back off exponentially
    // when the node keeps not answering so we stop spamming it (and the log).
    if (pollPending && millis() - awaitingSince > responseTimeoutMs)
    {
        pollPending = false;
        awaitingResponse = false;
        pollIntervalMs = min(pollIntervalMs * 2, maxPollIntervalMs);
        bleLogf("MeshCore poll timeout (next in %lus)", (unsigned long)(pollIntervalMs / 1000));
        lastPollMs = millis();
    }
}

bool MeshCoreClient::sendMeshNotification(const char *message)
{
    if (!isConnected())
    {
        bleLog("MeshCore not connected");
        return false;
    }

    // Prefer a "bontastic" channel, else the public channel (index 0)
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
        msgLen = 133; // MeshCore text limit

    uint8_t frame[7 + 134];
    size_t i = 0;
    frame[i++] = CMD_SEND_CHANNEL_TXT_MSG;
    frame[i++] = 0x00; // txt_type: plain
    frame[i++] = (uint8_t)chIdx;
    memcpy(&frame[i], &ts, 4);
    i += 4;
    memcpy(&frame[i], message, msgLen);
    i += msgLen;

    bleLogf("MeshCore send to channel %d: %s", chIdx, message);
    if (!writeFrame(frame, i))
    {
        return false;
    }

    // Wait briefly for the send confirmation (PKT_MSG_SENT or PKT_OK).
    // PKT_ERROR means the device rejected the message.
    unsigned long deadline = millis() + 3000;
    awaitingResponse = true;
    awaitingSince = millis();
    sendFailed = false;
    while (millis() < deadline && awaitingResponse)
    {
        drainIncoming();
        if (!awaitingResponse)
            break;
        delay(10);
    }
    bool ok = awaitingResponse ? false : !sendFailed;
    awaitingResponse = false;
    if (!ok)
    {
        bleLogf("MeshCore send to channel %d failed (%s)", chIdx,
                sendFailed ? "device returned ERROR" : "no confirmation");
    }
    return ok;
}
