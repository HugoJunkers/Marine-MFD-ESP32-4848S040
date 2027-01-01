#include "Arduino.h"
#include <NMEA2000.h>
#include "driver/twai.h"
#define protected public
#include "../src/n2k_twai.h"
#undef protected
#include <cassert>
#include <deque>
#include <iostream>

uint32_t fake_ms=1000;
static twai_state_t state=TWAI_STATE_STOPPED;
static bool installed=false;
static uint32_t nextAlert=0, txAlert=TWAI_ALERT_TX_SUCCESS;
static unsigned sends=0, starts=0, stops=0, recoverCalls=0;
static std::deque<twai_message_t> rx;
extern "C" uint32_t millis(); // defined inline by Arduino stub
esp_err_t twai_driver_install(const twai_general_config_t*g,const twai_timing_config_t*,const twai_filter_config_t*){
    assert(g->tx_queue_len==0); assert(g->rx_queue_len==250); installed=true;return ESP_OK;}
esp_err_t twai_driver_uninstall(){installed=false;return ESP_OK;}
esp_err_t twai_start(){assert(installed); ++starts;state=TWAI_STATE_RUNNING;rx.clear();return ESP_OK;}
esp_err_t twai_stop(){assert(state==TWAI_STATE_RUNNING);++stops;state=TWAI_STATE_STOPPED;return ESP_OK;}
esp_err_t twai_initiate_recovery(){assert(state==TWAI_STATE_BUS_OFF);++recoverCalls;state=TWAI_STATE_RECOVERING;return ESP_OK;}
esp_err_t twai_get_status_info(twai_status_info_t*s){*s={};s->state=state;return installed?ESP_OK:ESP_FAIL;}
esp_err_t twai_read_alerts(uint32_t*a,uint32_t ticks){
    if(nextAlert){*a=nextAlert;nextAlert=0;return ESP_OK;}
    fake_ms+=ticks;return ESP_FAIL;}
esp_err_t twai_transmit(const twai_message_t*m,unsigned){assert(state==TWAI_STATE_RUNNING);assert(m->extd && !m->rtr && m->data_length_code<=8);++sends;nextAlert=txAlert;if(txAlert&TWAI_ALERT_BUS_OFF)state=TWAI_STATE_BUS_OFF;return ESP_OK;}
esp_err_t twai_receive(twai_message_t*m,unsigned){if(rx.empty())return ESP_FAIL;*m=rx.front();rx.pop_front();return ESP_OK;}
int main(){
    MfdN2kTwai n(1,2);
    n.SetN2kCANReceiveFrameBufSize(250);
    assert(n.CANOpen()); assert(n.online()); assert(starts==1);
    // Receive only valid extended data frames; keep raw diagnostics.
    twai_message_t q{};q.identifier=0x1f11202; q.data_length_code=8;q.data[0]=42;
    rx.push_back(q); q.extd=1;rx.push_back(q);
    unsigned long id=0;unsigned char len=0, data[8]{};
    assert(n.CANGetFrame(id,len,data) && id==q.identifier && len==8 && data[0]==42);
    assert(n.rawFrames()==2);
    // Successful single in-flight transmission.
    assert(n.CANSendFrame(id,len,data,false)); assert(sends==1);
    // Failed transmission is not re-sent or enqueued.
    txAlert=TWAI_ALERT_TX_FAILED;
    assert(!n.CANSendFrame(id,len,data,false)); assert(n.txFailures()==1 && sends==2);
    n.service(); assert(sends==2);
    // Bus-off -> complete native recovery -> fresh generation.
    txAlert=TWAI_ALERT_BUS_OFF;
    assert(!n.CANSendFrame(id,len,data,false)); assert(!n.online() && n.generation()==1);
    n.service();assert(state==TWAI_STATE_RECOVERING && recoverCalls==1);
    n.service();assert(!n.online());
    state=TWAI_STATE_STOPPED;nextAlert=TWAI_ALERT_BUS_RECOVERED;
    n.service();assert(n.online() && n.recoveries()==1 && starts==2 && sends==3);
    // Timeout stops and restarts the controller; no old frame is replayed.
    txAlert=0;
    assert(!n.CANSendFrame(id,len,data,false));assert(!n.online() && stops==1 && n.generation()==2);
    n.service();assert(n.online() && n.recoveries()==2 && starts==3 && sends==4);
    // Ordinary silence cannot restart a healthy controller.
    fake_ms+=60000;n.service();assert(n.online() && starts==3 && sends==4);
    std::cout<<"PASS: RX filter, TX result, no replay, bus-off recovery, TX timeout, healthy silence\n";
}
