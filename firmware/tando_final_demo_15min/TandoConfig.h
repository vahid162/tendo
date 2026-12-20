#pragma once

#include <Arduino.h>

// GC9A01 displays share clock and data only.
#define TFT_SCLK    4
#define TFT_MOSI    5
#define LEFT_DC     6
#define LEFT_CS     7
#define LEFT_RST    15
#define RIGHT_DC    18
#define RIGHT_CS    16
#define RIGHT_RST   17
// Set to 1 only if the independent test works in software SPI mode alone.
#define TANDO_SOFT_SPI 0
const uint32_t TFT_INIT_HZ = 1000000;
const uint32_t TFT_DRAW_HZ = 40000000;
#define TOUCH_PIN   8
// ADC1_CH8, divided adapter input (~2.5 V). Never use raw VBUS.
constexpr uint8_t CHARGER_SENSE_PIN = 9;
constexpr uint32_t CHARGER_ON_MV = 1800;
constexpr uint32_t CHARGER_OFF_MV = 800;
constexpr uint32_t CHARGER_POLL_MS = 25;
constexpr uint32_t CHARGER_STABLE_MS = 250;
constexpr uint32_t CHARGER_RESUME_MS = 500;  // Includes release debounce.
constexpr uint32_t CHARGER_NAP_US = 25000;
#define RFID_SCK    10
#define RFID_MISO   11
#define RFID_MOSI   12
#define RFID_SS     13
#define RFID_RST    14
#define REACTION_LED_PIN 21
constexpr int FRAME_W = 240;
constexpr int FRAME_H = 240;
constexpr int RING_INSET = 1;
constexpr int FACE_MARGIN = 20;  // Only the central 200x200 animates between ring changes.

// RFID identities; keep these synchronized with the physical tags.
const byte FOOD1_UID[] = { 0xD6, 0x68, 0x15, 0xAA };
const byte FOOD1_UID_SIZE = sizeof(FOOD1_UID);
const byte FOOD2_UID[] = { 0xA6, 0xF1, 0x49, 0xAA };
const byte FOOD2_UID_SIZE = sizeof(FOOD2_UID);
const byte SLEEP_UID[] = { 0xD3, 0x26, 0x56, 0x09 };
const byte SLEEP_UID_SIZE = sizeof(SLEEP_UID);

// Shared eye-canvas geometry.
constexpr int SCREEN_CX = FRAME_W / 2;
constexpr int SCREEN_CY = FRAME_H / 2;
constexpr int EYE_BASE_Y = SCREEN_CY - 4;

// Demo time and SLEEP thresholds use Active Demo Time.
const uint32_t STAGE_MS = 10UL * 60UL * 1000UL;
const uint32_t TOTAL_DEMO_MS = 30UL * 60UL * 1000UL;
const uint32_t SLEEP_CREDIT_WINDOW_START_MS = 6UL * 60UL * 1000UL;
const uint32_t SLEEP_REQUEST_START_MS = 9UL * 60UL * 1000UL;
const uint32_t INACTIVITY_PAUSE_MS = 60UL * 1000UL;
const uint32_t NVS_CHECKPOINT_MS = 15UL * 1000UL;
const uint8_t TOTAL_VISUAL_CREDITS = 9;

// One care credit per family in the current stage.
const uint8_t CARE_PET_BIT   = 0x01;
const uint8_t CARE_FOOD_BIT  = 0x02;
const uint8_t CARE_SLEEP_BIT = 0x04;

// Keep the rc.8 v5 persistence format; modularization does not reset state.
const uint32_t NVS_STATE_VERSION = 5;

// System reaction queue bits.
const uint8_t PENDING_UNLOCK_STAGE2 = 0x01;
const uint8_t PENDING_UNLOCK_STAGE3 = 0x02;

// Visual and reaction-LED timing.
const uint32_t RING_PULSE_MS = 850;
const uint32_t LED_PWM_FREQ = 5000;
const uint8_t LED_PWM_RES_BITS = 8;
const uint8_t LED_PWM_OLD_CHANNEL = 0;
const uint8_t LED_BASE_DUTY = 31;
const uint8_t LED_REACTION_PEAK = 180;
const uint8_t LED_STAGE_PEAK = 230;
const uint8_t LED_COMPLETE_PEAK = 255;
const uint32_t LED_ATTACK_MS = 180;
const uint32_t LED_HOLD_MS = 220;
const uint32_t LED_RELEASE_MS = 450;
const uint32_t LED_GAP_MS = 150;
const uint32_t LED_CYCLE_MS = LED_ATTACK_MS + LED_HOLD_MS + LED_RELEASE_MS + LED_GAP_MS;

// Sleep, blink, and neutral reaction handoff timing.
const uint32_t SLEEP_WAKE_MS = 1700;
const uint32_t BLINK_CLOSE_MS = 90;
const uint32_t BLINK_HOLD_MS = 45;
const uint32_t BLINK_OPEN_MS = 135;
const uint32_t REACTION_SETTLE_MS = 240;

// Generic eye-only autonomous personality timing.
const uint32_t AUTO_SHORT_MIN_MS = 8UL * 1000UL;
const uint32_t AUTO_SHORT_MAX_MS = 20UL * 1000UL;
const uint32_t AUTO_MEDIUM_MIN_MS = 20UL * 1000UL;
const uint32_t AUTO_MEDIUM_MAX_MS = 55UL * 1000UL;
const uint32_t AUTO_LONG_MIN_MS = 55UL * 1000UL;
const uint32_t AUTO_LONG_MAX_MS = 120UL * 1000UL;

// Hunger and PET requests share a stage-local wall-clock schedule.
const uint8_t HUNGER_REQUESTS_PER_STAGE = 10;
const uint8_t PET_REQUESTS_PER_STAGE = 10;
const uint32_t HUNGER_REQUEST_DURATION_MS = 10UL * 1000UL;
const uint32_t PET_REQUEST_DURATION_MS = 10UL * 1000UL;
const uint32_t CARE_REQUEST_SLOT_MS = 60UL * 1000UL;
const uint32_t CARE_REQUEST_EARLY_MIN_MS = 5UL * 1000UL;
const uint32_t CARE_REQUEST_EARLY_MAX_MS = 15UL * 1000UL;
const uint32_t CARE_REQUEST_LATE_MIN_MS = 35UL * 1000UL;
const uint32_t CARE_REQUEST_LATE_MAX_MS = 45UL * 1000UL;
const uint32_t CARE_REQUEST_RETRY_GAP_MIN_MS = 5UL * 1000UL;
const uint32_t CARE_REQUEST_RETRY_GAP_MAX_MS = 10UL * 1000UL;
const uint32_t CARE_REQUEST_COLLISION_DEFER_MIN_MS = 3UL * 1000UL;
const uint32_t CARE_REQUEST_COLLISION_DEFER_MAX_MS = 8UL * 1000UL;
const uint32_t CARE_REQUEST_VISUAL_COOLDOWN_MS = 5UL * 1000UL;

// TTP223 in momentary, active-HIGH mode. All times are in milliseconds.
const uint32_t PET_MIN_MS = 500;
const uint32_t DEBOUNCE_MS = 50;
const uint32_t COOLDOWN_MS = 800;

// RFID removal debounce and main-loop polling intervals.
const uint32_t RFID_REARM_MS = 500;
const uint32_t FRAME_MS = 34;
constexpr uint32_t SLEEP_SETTLED_MS = 4000;  // Eyelids finish closing at 3600 ms.
constexpr uint32_t SLEEP_FRAME_MS = 125;
constexpr uint32_t SLEEP_CPU_MHZ = 80;
const uint32_t TOUCH_POLL_MS = 20;
const uint32_t RFID_POLL_MS = 80;
constexpr uint8_t RFID_FAILURE_LIMIT = 3;
constexpr uint8_t RFID_BURST_LIMIT = 5;
constexpr uint32_t RFID_BURST_MS = 4000;
constexpr uint32_t RFID_RECOVERY_GAP_MS = 5000;
