#pragma once
#include "Arduino.h"
using esp_err_t=int;
#define ESP_OK 0
#define ESP_FAIL -1
inline const char* esp_err_to_name(esp_err_t){return "fake";}
enum twai_state_t {TWAI_STATE_STOPPED,TWAI_STATE_RUNNING,TWAI_STATE_BUS_OFF,TWAI_STATE_RECOVERING};
struct twai_status_info_t {twai_state_t state; uint32_t msgs_to_tx,msgs_to_rx,tx_error_counter,rx_error_counter,tx_failed_count,rx_missed_count,rx_overrun_count,arb_lost_count,bus_error_count;};
struct twai_general_config_t {unsigned tx_queue_len,rx_queue_len,alerts_enabled;};
struct twai_timing_config_t {};
struct twai_filter_config_t {};
struct twai_message_t {uint32_t identifier; uint8_t extd,rtr,ss,data_length_code,data[8];};
#define TWAI_MODE_NORMAL 0
#define TWAI_GENERAL_CONFIG_DEFAULT(tx,rx,mode) {}
#define TWAI_TIMING_CONFIG_250KBITS() {}
#define TWAI_FILTER_CONFIG_ACCEPT_ALL() {}
#define TWAI_ALERT_TX_SUCCESS (1u<<0)
#define TWAI_ALERT_TX_FAILED (1u<<1)
#define TWAI_ALERT_RX_QUEUE_FULL (1u<<2)
#define TWAI_ALERT_BUS_ERROR (1u<<3)
#define TWAI_ALERT_BUS_OFF (1u<<4)
#define TWAI_ALERT_BUS_RECOVERED (1u<<5)
#define TWAI_ALERT_ERR_PASS (1u<<6)
#define TWAI_ALERT_ARB_LOST (1u<<7)
esp_err_t twai_driver_install(const twai_general_config_t*, const twai_timing_config_t*, const twai_filter_config_t*);
esp_err_t twai_driver_uninstall();
esp_err_t twai_start();
esp_err_t twai_stop();
esp_err_t twai_initiate_recovery();
esp_err_t twai_get_status_info(twai_status_info_t*);
esp_err_t twai_read_alerts(uint32_t*,uint32_t);
esp_err_t twai_transmit(const twai_message_t*, unsigned);
esp_err_t twai_receive(twai_message_t*, unsigned);
