#pragma once
#include <cstdint>
namespace tracker {
// Keep the previous slot available until the display, sensor, core self-test
// and network worker have initialized. Internet connectivity is optional.
enum class Verdict { Skip, Accept, RollBack };
constexpr Verdict bootVerdict(bool pending, bool screen, bool sensor, bool self, bool worker) {
  if (!pending) return Verdict::Skip;
  return screen && sensor && self && worker ? Verdict::Accept:Verdict::RollBack;
}
}

#ifdef ARDUINO_ARCH_ESP32
#include <esp_ota_ops.h>
#include <Arduino.h>
namespace tracker {
inline void verifyImage(bool screen,bool sensor,bool self,bool worker) {
#ifdef CONFIG_APP_ROLLBACK_ENABLE
  esp_ota_img_states_t state;
  bool pending=esp_ota_get_state_partition(esp_ota_get_running_partition(),&state)==ESP_OK &&
               state==ESP_OTA_IMG_PENDING_VERIFY;
  switch (bootVerdict(pending,screen,sensor,self,worker)) {
    case Verdict::Accept:
      Serial.printf("[ota] Boot approval: %s\n",esp_err_to_name(esp_ota_mark_app_valid_cancel_rollback()));
      break;
    case Verdict::RollBack:
      Serial.println("[ota] Hardware checks failed. Trying previous slot.");
      Serial.printf("[ota] Recovery: %s\n",esp_err_to_name(esp_ota_mark_app_invalid_rollback_and_reboot()));
      break;
    case Verdict::Skip: break;
  }
#endif
}
}
#endif
