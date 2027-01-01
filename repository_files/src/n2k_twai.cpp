#include "n2k_twai.h"
#include <cstring>

// No second (NMEA2000-library) transmit FIFO: a failed steering command must
// not reappear later via ParseMessages()->SendFrames(). No driver TX FIFO either.
void MfdN2kTwai::InitCANFrameBuffers() {
    MaxCANSendFrames = 0;
    tNMEA2000::InitCANFrameBuffers();
}

bool MfdN2kTwai::CANOpen() {
    if (installed_) return running_;

    // Installed on core 0 by nmea_task; the RGB DMA interrupt stays on core 1.
    twai_general_config_t g = TWAI_GENERAL_CONFIG_DEFAULT(tx_, rx_, TWAI_MODE_NORMAL);
    g.rx_queue_len = MaxCANReceiveFrames >= 10 ? MaxCANReceiveFrames : 250;
    g.tx_queue_len = 0;
    g.alerts_enabled = TWAI_ALERT_TX_SUCCESS | TWAI_ALERT_TX_FAILED |
        TWAI_ALERT_RX_QUEUE_FULL | TWAI_ALERT_BUS_ERROR | TWAI_ALERT_BUS_OFF |
        TWAI_ALERT_BUS_RECOVERED | TWAI_ALERT_ERR_PASS | TWAI_ALERT_ARB_LOST;
    // The native driver handles FIFO draining, overrun and error interrupts.
    const twai_timing_config_t t = TWAI_TIMING_CONFIG_250KBITS();
    const twai_filter_config_t f = TWAI_FILTER_CONFIG_ACCEPT_ALL();
    esp_err_t e = twai_driver_install(&g, &t, &f);
    if (e != ESP_OK) {
        Serial.printf("[TWAI] install failed: %s\n", esp_err_to_name(e));
        return false;
    }
    installed_ = true;
    e = twai_start();
    if (e != ESP_OK) {
        Serial.printf("[TWAI] start failed: %s\n", esp_err_to_name(e));
        twai_driver_uninstall();
        installed_ = false;
        return false;
    }
    running_ = true;
    Serial.printf("[TWAI] 250 kbit/s, core=%d RX queue=%u TX queue=0\n",
                  xPortGetCoreID(), unsigned(g.rx_queue_len));
    return true;
}

bool MfdN2kTwai::status(twai_status_info_t &s) const {
    return installed_ && twai_get_status_info(&s) == ESP_OK;
}

void MfdN2kTwai::collectAlerts(uint32_t waitTicks) {
    uint32_t a = 0;
    if (installed_ && twai_read_alerts(&a, waitTicks) == ESP_OK) alerts_ |= a;
}

// Only called between ParseMessages() calls: discard incomplete fast packets
// from before the controller outage so that no message crosses generations.
void MfdN2kTwai::discardPartialRx() {
    if (N2kCANMsgBuf)
        for (unsigned i=0; i<MaxN2kCANMsgs; ++i) N2kCANMsgBuf[i].FreeMessage();
}

void MfdN2kTwai::markOffline() {
    if (running_) {
        running_ = false;
        ++generation_;  // invalidate all queued GUI commands
    }
}

void MfdN2kTwai::service() {
    if (!installed_) return;
    collectAlerts();
    twai_status_info_t s{};
    if (!status(s)) {
        markOffline();
        return;
    }
    const uint32_t now = millis();
    if (s.state == TWAI_STATE_BUS_OFF) {
        markOffline();
        // Native recovery waits for the required bus-idle sequences.
        if (!recoveryPending_ || uint32_t(now - lastRecoveryAttempt_) >= 1000) {
            lastRecoveryAttempt_ = now;
            recoveryPending_ = true;
            const esp_err_t e = twai_initiate_recovery();
            Serial.printf("[TWAI] BUS_OFF: TEC=%u REC=%u recovery=%s\n",
                          unsigned(s.tx_error_counter), unsigned(s.rx_error_counter), esp_err_to_name(e));
        }
    } else if (s.state == TWAI_STATE_RECOVERING) {
        markOffline();
        recoveryPending_ = true;
    } else if (s.state == TWAI_STATE_STOPPED) {
        markOffline();
        // An installed controller should only be stopped intentionally or
        // after bus recovery. Retry a failed restart at a bounded rate.
        if (!restartPending_ || uint32_t(now - lastRecoveryAttempt_) >= 250 ||
            recoveryPending_) {
            lastRecoveryAttempt_ = now;
            if (twai_start() == ESP_OK) {
                ++recoveries_;
                recoveryPending_ = restartPending_ = false;
                running_ = true;
                Serial.println("[TWAI] restarted; waiting for fresh pilot status");
            } else {
                recoveryPending_ = false;
                restartPending_ = true;
                Serial.println("[TWAI] restart failed; retry pending");
            }
        }
    } else if (s.state == TWAI_STATE_RUNNING) {
        if (restartPending_) {
            // A stop may race with BUS_OFF. Never enable TX until a successful
            // stop/restart or native recovery has actually completed.
            if (uint32_t(now - lastRecoveryAttempt_) >= 250) {
                lastRecoveryAttempt_ = now;
                (void)twai_stop();
            }
        } else {
            running_ = true;
        }
    }
}

bool MfdN2kTwai::CANGetFrame(unsigned long &id, unsigned char &len, unsigned char *data) {
    if (!running_) return false;
    // Filter out non-NMEA frames without blocking ParseMessages.
    for (unsigned i = 0; i < 8; ++i) {
        twai_message_t m{};
        if (twai_receive(&m, 0) != ESP_OK) return false;
        ++rawFrames_;
        rawLastMs_ = millis();
        if (!m.extd || m.rtr || m.data_length_code > 8) continue;
        id = m.identifier;
        len = m.data_length_code;
        memcpy(data, m.data, len);
        return true;
    }
    return false;
}

bool MfdN2kTwai::CANSendFrame(unsigned long id, unsigned char len, const unsigned char *data, bool) {
    if (!running_ || len > 8) return false;
    // One frame in hardware, no software TX FIFO. Normal CAN arbitration
    // retries are permitted within the 30 ms deadline. A stalled transmission
    // is aborted; the application never replays a failed fast packet.
    collectAlerts();
    twai_message_t m{};
    m.identifier = id;
    m.extd = 1;
    m.ss = 0;
    m.data_length_code = len;
    memcpy(m.data, data, len);
    if (twai_transmit(&m, 0) != ESP_OK) {
        ++txFailures_;
        return false;
    }

    const uint32_t start = millis();
    do {
        uint32_t a = 0;
        if (twai_read_alerts(&a, 1) == ESP_OK) {
            alerts_ |= a;
            if (a & TWAI_ALERT_BUS_OFF) {
                ++txFailures_;
                markOffline();
                return false;
            }
            if (a & TWAI_ALERT_TX_FAILED) {
                ++txFailures_;
                return false;
            }
            if (a & TWAI_ALERT_TX_SUCCESS) return true;
        }
    } while (uint32_t(millis() - start) < 30);

    // Unexpected hardware/interrupt TX stall: cancel rather than allow a
    // command to be sent later. Native stop/start only when state is RUNNING.
    ++txFailures_;
    markOffline();
    restartPending_ = true;
    lastRecoveryAttempt_ = millis();
    twai_status_info_t s{};
    if (status(s) && s.state == TWAI_STATE_RUNNING) {
        const esp_err_t e = twai_stop();
        if (e == ESP_OK) lastRecoveryAttempt_ = millis() - 250u;
        Serial.printf("[TWAI] TX timeout; stop=%s\n", esp_err_to_name(e));
    }
    return false;
}
