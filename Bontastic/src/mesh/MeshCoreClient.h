#pragma once

#include "MeshClient.h"

#include "NimBLEDevice.h"
#include <deque>
#include <string>

// Client for a MeshCore companion node over the BLE "serial" (NUS) service.
// Speaks the MeshCore companion protocol: binary frames written to the RX
// characteristic; each notification on the TX characteristic is one frame.
// Commands are poll-based: CMD_SYNC_NEXT_MESSAGE pulls queued mesh messages.
class MeshCoreClient : public MeshClient
{
public:
    MeshCoreClient();

    const char *protocolName() const override { return "MeshCore"; }
    bool connect() override;
    void loop() override;
    bool isConnected() const override;
    bool sendMeshNotification(const char *message) override;

private:
    // Companion protocol opcodes (see MeshCore docs/companion_protocol.md)
    enum : uint8_t
    {
        CMD_APP_START = 0x01,
        CMD_SEND_CHANNEL_TXT_MSG = 0x03,
        CMD_SYNC_NEXT_MESSAGE = 0x0A,
        CMD_GET_BATT_AND_STORAGE = 0x14,
        CMD_DEVICE_QUERY = 0x16,
        CMD_GET_CHANNEL = 0x1F,
        CMD_SET_DEVICE_TIME = 0x06,
        CMD_SEND_TXT_MSG = 0x02,
    };

    // Firmware -> app frame types
    enum : uint8_t
    {
        PKT_OK = 0x00,
        PKT_ERROR = 0x01,
        PKT_SELF_INFO = 0x05,
        PKT_MSG_SENT = 0x06,
        PKT_CONTACT_MSG_RECV = 0x07,
        PKT_CHANNEL_MSG_RECV = 0x08,
        PKT_CURR_TIME = 0x09,
        PKT_NO_MORE_MSGS = 0x0A,
        PKT_BATT = 0x0C,
        PKT_DEVICE_INFO = 0x0D,
        PKT_CONTACT_MSG_RECV_V3 = 0x10,
        PKT_CHANNEL_MSG_RECV_V3 = 0x11,
        PKT_CHANNEL_INFO = 0x12,
        PKT_ADVERT = 0x80,
        PKT_ACK = 0x82,
        PKT_MSG_WAITING = 0x83,
        PKT_LOG_DATA = 0x88,
    };

    ~MeshCoreClient() override;

    void handleFrame(const uint8_t *data, size_t len);
    void handleChannelMsg(const uint8_t *data, size_t len, bool v3);
    void handleContactMsg(const uint8_t *data, size_t len, bool v3);

    bool writeFrame(const uint8_t *data, size_t len);
    void queueFrame(const uint8_t *data, size_t len);

    // Send a command and wait for a specific response frame type.
    bool sendCommandAwait(const uint8_t *cmd, size_t len, uint8_t expectType, unsigned long timeoutMs);

    void drainIncoming();                 // process queued RX frames
    void startPolling();                  // send CMD_SYNC_NEXT_MESSAGE
    void fetchChannels(uint8_t count);    // read channel names
    int findChannelIndex(const char *name) const;
    const char *channelName(uint8_t idx) const;

    std::string rxServiceUUID = "6e400001-b5a3-f393-e0a9-e50e24dcca9e";
    std::string rxCharUUID = "6e400002-b5a3-f393-e0a9-e50e24dcca9e";
    std::string txCharUUID = "6e400003-b5a3-f393-e0a9-e50e24dcca9e";

    NimBLEClient *bleClient = nullptr;
    NimBLERemoteCharacteristic *rxChar = nullptr; // we write
    NimBLERemoteCharacteristic *txChar = nullptr; // we get notified on

    std::deque<std::string> frameQueue; // RX frames awaiting processing
    std::deque<std::string> channelNames;
    uint8_t maxChannels = 8;

    bool connected = false;

public:
    // Set from BLE disconnect callback (static because NimBLE callbacks are free-standing)
    static volatile bool s_connected;

private:
    bool awaitingResponse = false;      // a command is outstanding
    unsigned long awaitingSince = 0;
    bool deviceTimeSet = false;
    bool channelsFetched = false;
    bool pollPending = false;           // CMD_SYNC_NEXT_MESSAGE outstanding
    bool msgWaiting = false;            // got PUSH_CODE_MSG_WAITING
    bool sendFailed = false;            // last command got PKT_ERROR

    // Duplicate suppression: a MeshCore node that reboots (power loss) can
    // replay recent messages; we keep a small ring of fingerprints of messages
    // we already printed and drop replays.
    static const size_t dedupSize = 32;
    uint32_t dedup[dedupSize] = {0};
    size_t dedupNext = 0;
    bool isDuplicate(uint32_t hash) const;

    unsigned long lastPollMs = 0;

    // Link recovery state
    unsigned long lastAttemptMs = 0;
    unsigned long retryMs = baseRetryMs;
    static const unsigned long baseRetryMs = 15000;
    static const unsigned long maxRetryMs = 60000;
    unsigned long pollIntervalMs = basePollIntervalMs; // grows on poll timeouts (backoff)
    static const unsigned long basePollIntervalMs = 1000;
    static const unsigned long maxPollIntervalMs = 30000;
    static const unsigned long responseTimeoutMs = 3000;
    static const size_t maxQueuedFrames = 16;
};
