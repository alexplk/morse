#include "drivers/radio.h"
#ifdef ARDUINO_ARCH_ESP32

// Uses the Bluetooth stack directly: NimBLE on the ESP32-S3, Bluedroid on the
// classic ESP32. The Arduino BLE library allocates memory for every advert it
// hears, and restarts advertising whenever the data changes.
#include "esp32-hal-bt.h"
#include "esp32-hal-alloc-ble-mem.h"  // keeps BLE memory from being freed at boot

// Both in 0.625 ms units. 100 ms is the shortest interval allowed for this kind
// of advert before Bluetooth 5.
static const uint16_t ADVERT_INTERVAL = 160;
static const uint16_t SCAN_INTERVAL = 80;  // window = interval, so always listening

// Manufacturer data under the ID reserved for testing
static const uint16_t COMPANY = 0xFFFF;
static const uint8_t AD_MANUFACTURER = 0xFF;

static QueueHandle_t heard;
static uint8_t advert[4 + MSG_MAX];
static volatile bool ready = false;  // the stack is up
static volatile bool listening = false;  // as asked for; may be waiting for the stack
static bool sending = false;

static int wrap(const uint8_t *data, int len) {
  len = min(len, MSG_MAX);
  advert[0] = 3 + len;
  advert[1] = AD_MANUFACTURER;
  advert[2] = COMPANY & 255;
  advert[3] = COMPANY >> 8;
  memcpy(advert + 4, data, len);
  return 4 + len;
}

// Runs on the Bluetooth task for every advert heard, so it only filters and queues
static void onAdvert(const uint8_t *d, int len) {
  for (int i = 0; i + 1 < len;) {
    int n = d[i];  // length of the rest of this field
    if (n == 0 || i + 1 + n > len) return;
    const uint8_t *body = d + i + 2;
    int bodyLen = n - 1;
    if (d[i + 1] == AD_MANUFACTURER && bodyLen >= 2 + MSG_FIXED && bodyLen <= 2 + MSG_MAX &&
        (body[0] | body[1] << 8) == COMPANY && body[2] == PROTOCOL_MAGIC) {
      RadioPacket p;
      p.at = millis();
      p.len = bodyLen - 2;
      memcpy(p.data, body + 2, p.len);
      xQueueSend(heard, &p, 0);
      return;
    }
    i += 1 + n;
  }
}

#if defined(CONFIG_BT_NIMBLE_ENABLED) && !defined(CONFIG_BT_BLUEDROID_ENABLED)

#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/util/util.h"

static uint8_t ownAddr;

static int onGapEvent(struct ble_gap_event *event, void *) {
  if (event->type == BLE_GAP_EVENT_DISC) onAdvert(event->disc.data, event->disc.length_data);
  return 0;
}

static void scanStart() {
  struct ble_gap_disc_params params = {};
  params.itvl = params.window = SCAN_INTERVAL;
  params.passive = 1;
  params.filter_duplicates = 0;  // the same device's data keeps changing
  int rc = ble_gap_disc(ownAddr, BLE_HS_FOREVER, &params, onGapEvent, nullptr);
  if (rc != 0 && rc != BLE_HS_EALREADY) Serial.printf("radio: scan failed %d\n", rc);
}

static void scanStop() { ble_gap_disc_cancel(); }

static void onSync() {
  ble_hs_util_ensure_addr(0);
  if (ble_hs_id_infer_auto(0, &ownAddr) != 0) return;
  ready = true;
  if (listening) scanStart();
}

static void onReset(int) { ready = sending = false; }

static void hostTask(void *) {
  nimble_port_run();
  nimble_port_freertos_deinit();
}

static bool stackBegin() {
  if (nimble_port_init() != ESP_OK) return false;
  ble_hs_cfg.sync_cb = onSync;
  ble_hs_cfg.reset_cb = onReset;
  nimble_port_freertos_init(hostTask);
  return true;
}

void radioSend(const uint8_t *data, int len) {
  if (!ready) return;
  int n = wrap(data, len);
  // A fresh start broadcasts right away instead of at the next interval
  if (sending) ble_gap_adv_stop();
  sending = false;
  if (ble_gap_adv_set_data(advert, n) != 0) return;
  struct ble_gap_adv_params params = {};
  params.conn_mode = BLE_GAP_CONN_MODE_NON;
  params.disc_mode = BLE_GAP_DISC_MODE_NON;
  params.itvl_min = params.itvl_max = ADVERT_INTERVAL;
  int rc = ble_gap_adv_start(ownAddr, nullptr, BLE_HS_FOREVER, &params, onGapEvent, nullptr);
  if (rc != 0) Serial.printf("radio: advert failed %d\n", rc);
  sending = rc == 0;
}

void radioStop() {
  if (!sending) return;
  ble_gap_adv_stop();
  sending = false;
}

#else

#include "esp_bt_main.h"
#include "esp_gap_ble_api.h"

static void scanStart() { esp_ble_gap_start_scanning(0); }  // forever
static void scanStop() { esp_ble_gap_stop_scanning(); }

static void onGapEvent(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param) {
  switch (event) {
    case ESP_GAP_BLE_SCAN_PARAM_SET_COMPLETE_EVT:
      ready = true;
      if (listening) scanStart();
      break;
    case ESP_GAP_BLE_SCAN_START_COMPLETE_EVT:
      if (param->scan_start_cmpl.status != ESP_BT_STATUS_SUCCESS) {
        Serial.printf("radio: scan failed %d\n", param->scan_start_cmpl.status);
      }
      break;
    case ESP_GAP_BLE_ADV_START_COMPLETE_EVT:
      if (param->adv_start_cmpl.status != ESP_BT_STATUS_SUCCESS) {
        Serial.printf("radio: advert failed %d\n", param->adv_start_cmpl.status);
      }
      break;
    case ESP_GAP_BLE_SCAN_RESULT_EVT:
      if (param->scan_rst.search_evt == ESP_GAP_SEARCH_INQ_RES_EVT) {
        onAdvert(param->scan_rst.ble_adv, param->scan_rst.adv_data_len);
      }
      break;
    default: break;
  }
}

static bool stackBegin() {
  if (!btStartMode(BT_MODE_BLE)) return false;
  if (esp_bluedroid_init() != ESP_OK || esp_bluedroid_enable() != ESP_OK) return false;
  if (esp_ble_gap_register_callback(onGapEvent) != ESP_OK) return false;
  static esp_ble_scan_params_t scan = {};
  scan.scan_type = BLE_SCAN_TYPE_PASSIVE;
  scan.own_addr_type = BLE_ADDR_TYPE_PUBLIC;
  scan.scan_filter_policy = BLE_SCAN_FILTER_ALLOW_ALL;
  scan.scan_interval = scan.scan_window = SCAN_INTERVAL;
  scan.scan_duplicate = BLE_SCAN_DUPLICATE_DISABLE;  // the same device's data keeps changing
  return esp_ble_gap_set_scan_params(&scan) == ESP_OK;
}

void radioSend(const uint8_t *data, int len) {
  if (!ready) return;
  int n = wrap(data, len);
  // A fresh start broadcasts right away instead of at the next interval. The
  // stack runs these in order.
  if (sending) esp_ble_gap_stop_advertising();
  sending = false;
  if (esp_ble_gap_config_adv_data_raw(advert, n) != ESP_OK) return;
  static esp_ble_adv_params_t params = {};
  params.adv_int_min = params.adv_int_max = ADVERT_INTERVAL;
  params.adv_type = ADV_TYPE_NONCONN_IND;
  params.own_addr_type = BLE_ADDR_TYPE_PUBLIC;
  params.channel_map = ADV_CHNL_ALL;
  params.adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY;
  sending = esp_ble_gap_start_advertising(&params) == ESP_OK;
}

void radioStop() {
  if (!sending) return;
  esp_ble_gap_stop_advertising();
  sending = false;
}

#endif

void radioListen(bool on) {
  if (on == listening) return;
  listening = on;
  if (!heard) {
    heard = xQueueCreate(16, sizeof(RadioPacket));
    if (!heard || !stackBegin()) Serial.println("radio: failed to start");
  } else if (ready) {
    if (on) scanStart();
    else scanStop();
  }
}

bool radioReceive(RadioPacket &p) { return heard && xQueueReceive(heard, &p, 0) == pdTRUE; }

#endif
