#pragma once

// Marine MFD v0.6.1: ESP-IDF TWAI transport for the existing NMEA2000 parser.
// All methods run exclusively in the pinned NMEA task, never in LVGL.
#include <Arduino.h>
#include <NMEA2000.h>
#include "driver/twai.h"

class MfdN2kTwai final : public tNMEA2000 {
public:
    MfdN2kTwai(gpio_num_t tx, gpio_num_t rx) : tx_(tx), rx_(rx) {}
    void service();
    void discardPartialRx();
    bool online() const { return running_; }
    uint32_t generation() const { return generation_; }
    uint32_t rawFrames() const { return rawFrames_; }
    uint32_t rawLastMs() const { return rawLastMs_; }
    uint32_t txFailures() const { return txFailures_; }
    uint32_t recoveries() const { return recoveries_; }
    uint32_t takeAlerts() { uint32_t a = alerts_; alerts_ = 0; return a; }
    bool status(twai_status_info_t &s) const;

protected:
    bool CANOpen() override;
    bool CANGetFrame(unsigned long &id, unsigned char &len, unsigned char *data) override;
    bool CANSendFrame(unsigned long id, unsigned char len, const unsigned char *data,
                      bool wait_sent = true) override;
    void InitCANFrameBuffers() override;

private:
    gpio_num_t tx_, rx_;
    bool installed_ = false, running_ = false, restartPending_ = false;
    bool recoveryPending_ = false;
    uint32_t generation_ = 0, rawFrames_ = 0, rawLastMs_ = 0;
    uint32_t txFailures_ = 0, recoveries_ = 0, alerts_ = 0;
    uint32_t lastRecoveryAttempt_ = 0;
    void markOffline();
    void collectAlerts(uint32_t waitTicks = 0);
};
