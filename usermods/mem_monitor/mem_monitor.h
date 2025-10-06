#pragma once
#include "wled.h"

/*
  Memory Monitor Usermod
  Logs (optional) and exposes basic heap statistics periodically to help debug ERR_LOW_MEM (33) events.
  Add -D USERMOD_MEM_MONITOR to build flags to enable.
*/

#ifndef MEM_MONITOR_INTERVAL_MS
#define MEM_MONITOR_INTERVAL_MS 10000UL
#endif

class MemMonitorUsermod : public Usermod {
  public:
    void setup() override {
      lastPrint = millis();
    }

    void loop() override {
      if (millis() - lastPrint < MEM_MONITOR_INTERVAL_MS) return;
      lastPrint = millis();
#ifdef ARDUINO_ARCH_ESP32
      uint32_t freeHeap = ESP.getFreeHeap();
      uint32_t minFree  = ESP.getMinFreeHeap();
  #ifdef CONFIG_IDF_TARGET_ESP32S3
      // largest free block gives better fragmentation insight
      uint32_t largest  = heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT);
  #else
      uint32_t largest  = heap_caps_get_largest_free_block(0x1800);
  #endif
#else
      uint32_t freeHeap = ESP.getFreeHeap();
      uint32_t minFree  = ESP.getFreeHeap();
      uint32_t largest  = freeHeap; // not available on ESP8266
#endif
      // Cache last values for JSON interface
      _free = freeHeap;
      _min  = minFree;
      _largest = largest;
#ifdef WLED_DEBUG
      USER_PRINTF("[mem] free=%lu min=%lu largest=%lu errFlag=%u\n", (unsigned long)freeHeap, (unsigned long)minFree, (unsigned long)largest, (unsigned)errorFlag);
#endif
    }

    void addToJsonInfo(JsonObject& root) override {
      JsonObject user = root["u"]; if (user.isNull()) user = root.createNestedObject("u");
      JsonArray infoArr = user.createNestedArray(F("Memory"));
      char buf[48];
      snprintf(buf, sizeof(buf), "free:%lu lrg:%lu", (unsigned long)_free, (unsigned long)_largest);
      infoArr.add(buf);
    }

    uint16_t getId() override { return 0xFA01; }
  private:
    unsigned long lastPrint = 0;
    uint32_t _free = 0, _min = 0, _largest = 0;
};
