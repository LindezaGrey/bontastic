#pragma once

#include "MeshClient.h"

#include "NimBLEDevice.h"
#include <deque>
#include <mutex>
#include <string>

class MeshCoreClient : public MeshClient
{
public:
    bool configure(NimBLEClient *client, bool startup) override;
    void loop() override;
    bool sendMeshNotification(const char *message) override;

private:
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

    void handleFrame(const uint8_t *data, size_t len);
    void handleChannelMsg(const uint8_t *data, size_t len, bool v3);
    void handleContactMsg(const uint8_t *data, size_t len, bool v3);

    bool writeFrame(const uint8_t *data, size_t len);
    void queueFrame(const uint8_t *data, size_t len);

    bool sendCommandAwait(const uint8_t *cmd, size_t len, uint8_t expectType, unsigned long timeoutMs);

    void drainIncoming();
    void startPolling();
    void fetchChannels(uint8_t count);
    int findChannelIndex(const char *name) const;
    const char *channelName(uint8_t idx) const;

    std::string rxServiceUUID = "6e400001-b5a3-f393-e0a9-e50e24dcca9e";
    std::string rxCharUUID = "6e400002-b5a3-f393-e0a9-e50e24dcca9e";
    std::string txCharUUID = "6e400003-b5a3-f393-e0a9-e50e24dcca9e";

    NimBLEClient *bleClient = nullptr;
    NimBLERemoteCharacteristic *rxChar = nullptr;
    NimBLERemoteCharacteristic *txChar = nullptr;

    std::deque<std::string> frameQueue;
    std::deque<std::string> channelNames;
    uint8_t maxChannels = 8;

    std::mutex queueMutex;
    int response = -1;
    unsigned long awaitingSince = 0;
    bool pollPending = false;
    bool msgWaiting = false;

    static const size_t dedupSize = 32;
    uint32_t dedup[dedupSize] = {0};
    size_t dedupNext = 0;
    bool isDuplicate(uint32_t hash);

    unsigned long lastPollMs = 0;

    unsigned long pollIntervalMs = basePollIntervalMs;
    static constexpr unsigned long basePollIntervalMs = 1000;
    static constexpr unsigned long maxPollIntervalMs = 30000;
    static constexpr unsigned long responseTimeoutMs = 3000;
    static const size_t maxQueuedFrames = 16;
};
