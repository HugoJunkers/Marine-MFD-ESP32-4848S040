#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <cmath>
#include <algorithm>
#define PROGMEM
#define F(s) s
#define DEG_TO_RAD (M_PI/180.0)
#define RAD_TO_DEG (180.0/M_PI)
#define MALLOC_CAP_INTERNAL 1
#define MALLOC_CAP_8BIT 2
#define GPIO_NUM_1 1
#define GPIO_NUM_2 2
#define ESP32_CAN_TX_PIN GPIO_NUM_1
#define ESP32_CAN_RX_PIN GPIO_NUM_2
using gpio_num_t=int;
using QueueHandle_t=void*;
using TaskHandle_t=void*;
using UBaseType_t=unsigned;
#define pdTRUE 1
#define pdPASS 1
#define pdMS_TO_TICKS(x) (x)
extern uint32_t fake_ms;
extern "C" inline uint32_t millis(){return fake_ms;}
inline uint32_t micros(){return fake_ms*1000u;}
inline void delay(unsigned n){fake_ms+=n;}
inline void vTaskDelay(unsigned n){fake_ms+=n;}
inline unsigned uxTaskGetStackHighWaterMark(TaskHandle_t){return 4000;}
inline int xPortGetCoreID(){return 0;}
inline void esp_restart(){}
inline int ledcAttach(int,int,int){return 1;}
inline int ledcWrite(int,int){return 1;}
inline void* ps_malloc(size_t n){return malloc(n);}
inline void* heap_caps_malloc(size_t n,unsigned){return malloc(n);}
#ifdef HOST_SNAPSHOT_QUEUE
// Actual one-slot copy semantics for the GUI snapshot integration test.
struct HostQueue { unsigned size; bool ready; void* data; };
inline QueueHandle_t xQueueCreate(unsigned,unsigned size){return new HostQueue{size,false,malloc(size)};}
inline int xQueueReceive(QueueHandle_t q,void* out,unsigned){auto* h=static_cast<HostQueue*>(q);if(!h||!h->ready)return 0;memcpy(out,h->data,h->size);h->ready=false;return pdTRUE;}
inline int xQueueOverwrite(QueueHandle_t q,const void* in){auto* h=static_cast<HostQueue*>(q);if(!h)return 0;memcpy(h->data,in,h->size);h->ready=true;return pdTRUE;}
inline int xQueueSend(QueueHandle_t q,const void* in,unsigned){return xQueueOverwrite(q,in);}
inline int xQueueReset(QueueHandle_t q){if(q)static_cast<HostQueue*>(q)->ready=false;return pdTRUE;}
#else
inline QueueHandle_t xQueueCreate(unsigned,unsigned){return nullptr;}
inline int xQueueReceive(QueueHandle_t,void*,unsigned){return 0;}
inline int xQueueSend(QueueHandle_t,const void*,unsigned){return 1;}
inline int xQueueOverwrite(QueueHandle_t,const void*){return 1;}
inline int xQueueReset(QueueHandle_t){return 1;}
#endif
inline int xTaskCreatePinnedToCore(void(*)(void*),const char*,unsigned,void*,unsigned,TaskHandle_t*,int){return 1;}
struct SerialType{void begin(int){} void println(const char*){} template<class... A> void printf(const char*,A...){} };
inline SerialType Serial;
struct EspType{unsigned getFreeHeap(){return 100000;}};
inline EspType ESP;
template<class T> T constrain(T v,T min,T max){return std::clamp(v,min,max);}
using std::min; using std::max;
