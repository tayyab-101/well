#include <Arduino.h>
#include <string.h>
#include "esp_log.h"
#include "nvs.h"
#include "pump_control.h"

static const char *TAG = "PUMP";

#define NVS_NAMESPACE "pump"
#define NVS_KEY_LATCHED "latched"
#define NVS_KEY_REASON "reason"

typedef enum {
    STATE_OFF,
    STATE_SET_PULSE,
    STATE_SET_VERIFY,
    STATE_ON,
    STATE_RESET_PULSE,
    STATE_RESET_VERIFY
} state_t;

typedef struct {
    bool stable;
    bool raw;
    uint32_t since;
} debounce_t;

static debounce_t s_phase[BL_PHASE_COUNT];
static debounce_t s_feedback;
static bool s_all_ok;

static state_t s_state;
static uint32_t s_state_since;
static int s_reset_retries;

static const char *s_reason = "boot";
static pump_fault_t s_fault = PUMP_FAULT_NONE;
static bool s_previous_latched;

static pump_status_t s_reported;
static bool s_reported_valid;

/* What is currently stored in NVS (-1 / empty = nothing yet) */
static int s_saved_latched = -1;
static char s_saved_reason[24];

static void debounce(debounce_t *d, bool raw, uint32_t now, uint32_t rise_ms, uint32_t fall_ms)
{
    if (raw != d->raw) {
        d->raw = raw;
        d->since = now;
    }
    if (d->stable != d->raw && now - d->since >= (d->raw ? rise_ms : fall_ms)) {
        d->stable = d->raw;
    }
}

static void enter(state_t state)
{
    s_state = state;
    s_state_since = millis();
}

/* The only two places that energise a coil. The other coil is always released first. */
static void pulse_set(void)
{
    BL_setResetCoil(false);
    BL_setSetCoil(true);
    enter(STATE_SET_PULSE);
}

static void pulse_reset(void)
{
    BL_setSetCoil(false);
    BL_setResetCoil(true);
    enter(STATE_RESET_PULSE);
}

static bool resetting(void)
{
    return s_state == STATE_RESET_PULSE || s_state == STATE_RESET_VERIFY;
}

static void start_reset(const char *reason)
{
    s_reason = reason;
    s_reset_retries = 0;
    pulse_reset();
}

static void load_state(void)
{
    nvs_handle_t nvs;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs) != ESP_OK) {
        return; /* nothing saved yet */
    }

    uint8_t latched = 0;
    if (nvs_get_u8(nvs, NVS_KEY_LATCHED, &latched) == ESP_OK) {
        s_saved_latched = latched != 0;
        s_previous_latched = latched != 0;
    }

    size_t length = sizeof(s_saved_reason);
    if (nvs_get_str(nvs, NVS_KEY_REASON, s_saved_reason, &length) != ESP_OK) {
        s_saved_reason[0] = '\0';
    }
    nvs_close(nvs);

    ESP_LOGI(TAG, "Saved state: latched=%d reason=%s", s_previous_latched, s_saved_reason);
}

/* Write to flash only when something changed, to limit wear. */
static void save_state(void)
{
    if (s_saved_latched == (int)s_feedback.stable && strcmp(s_saved_reason, s_reason) == 0) {
        return;
    }

    nvs_handle_t nvs;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs);
    if (err == ESP_OK) {
        err = nvs_set_u8(nvs, NVS_KEY_LATCHED, s_feedback.stable);
        if (err == ESP_OK) {
            err = nvs_set_str(nvs, NVS_KEY_REASON, s_reason);
        }
        if (err == ESP_OK) {
            err = nvs_commit(nvs);
        }
        nvs_close(nvs);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Could not save state: %s", esp_err_to_name(err));
    }

    /* Remember the attempt even on failure, so we do not hammer the flash */
    s_saved_latched = s_feedback.stable;
    strlcpy(s_saved_reason, s_reason, sizeof(s_saved_reason));
}

void pump_control_init(void)
{
    BL_init();
    load_state();

    uint32_t now = millis();
    s_feedback.raw = s_feedback.stable = BL_readFeedback();
    s_feedback.since = now;
    for (int i = 0; i < BL_PHASE_COUNT; i++) {
        s_phase[i].since = now;
    }

    /* A latching relay stays closed through a power cut: always release it */
    start_reset("boot");
}

void pump_control_update(void)
{
    uint32_t now = millis();

    bool all_ok = true;
    for (int i = 0; i < BL_PHASE_COUNT; i++) {
        debounce(&s_phase[i], BL_readPhase(i), now, PUMP_PHASE_OK_MS, PUMP_PHASE_LOSS_MS);
        BL_setPhaseLed(i, s_phase[i].stable);
        all_ok = all_ok && s_phase[i].stable;
    }
    BL_setPhasesOk(all_ok);
    debounce(&s_feedback, BL_readFeedback(), now, PUMP_FEEDBACK_MS, PUMP_FEEDBACK_MS);

    bool phase_lost = s_all_ok && !all_ok;
    s_all_ok = all_ok;
    if (phase_lost && !resetting()) {
        start_reset("phase_loss");
    }

    uint32_t elapsed = now - s_state_since;

    switch (s_state) {
    case STATE_SET_PULSE:
        if (elapsed >= PUMP_PULSE_MS) {
            BL_setSetCoil(false);
            enter(STATE_SET_VERIFY);
        }
        break;

    case STATE_SET_VERIFY:
        if (elapsed >= PUMP_VERIFY_MS) {
            if (s_feedback.stable) {
                s_reason = "command_on";
                enter(STATE_ON);
            } else {
                s_fault = PUMP_FAULT_SET_FAILED;
                start_reset("set_failed");
            }
        }
        break;

    case STATE_ON:
        if (!s_feedback.stable) {
            start_reset("feedback_lost"); /* tripped or switched off outside the ESP32 */
        }
        break;

    case STATE_RESET_PULSE:
        if (elapsed >= PUMP_PULSE_MS) {
            BL_setResetCoil(false);
            enter(STATE_RESET_VERIFY);
        }
        break;

    case STATE_RESET_VERIFY:
        if (elapsed >= PUMP_VERIFY_MS) {
            if (!s_feedback.stable) {
                enter(STATE_OFF);
            } else if (s_reset_retries < PUMP_RESET_RETRIES) {
                s_reset_retries++;
                pulse_reset();
            } else {
                s_fault = PUMP_FAULT_RESET_FAILED;
                ESP_LOGE(TAG, "Relay did not release");
                enter(STATE_OFF);
            }
        }
        break;

    case STATE_OFF:
        /* After reset_failed, wait for an "off" command instead of pulsing forever */
        if (s_feedback.stable && s_fault != PUMP_FAULT_RESET_FAILED) {
            start_reset("unexpected_latch");
        }
        break;
    }

    save_state();
}

bool pump_control_request(pump_cmd_t cmd, const char **reason)
{
    if (cmd == PUMP_CMD_OFF) {
        if (!s_feedback.stable) {
            s_fault = PUMP_FAULT_NONE;
        }
        start_reset("command_off");
        *reason = "ok";
        return true;
    }

    if (cmd != PUMP_CMD_ON) {
        *reason = "invalid_command";
        return false;
    }

    if (s_fault != PUMP_FAULT_NONE) {
        *reason = "fault_active";
    } else if (!s_all_ok) {
        *reason = "phase_missing";
    } else if (s_state == STATE_ON || s_state == STATE_SET_PULSE || s_state == STATE_SET_VERIFY) {
        *reason = "already_on";
        return true;
    } else if (resetting()) {
        *reason = "busy";
    } else {
        s_reason = "command_on";
        pulse_set();
        *reason = "ok";
        return true;
    }
    return false;
}

void pump_control_get_status(pump_status_t *status)
{
    status->latched = s_feedback.stable;
    for (int i = 0; i < BL_PHASE_COUNT; i++) {
        status->phases[i] = s_phase[i].stable;
    }
    status->reason = s_reason;
    status->fault = s_fault;
    status->previous_latched = s_previous_latched;
}

bool pump_control_take_status_changed(void)
{
    pump_status_t now;
    pump_control_get_status(&now);

    bool changed = !s_reported_valid ||
                   now.latched != s_reported.latched ||
                   now.fault != s_reported.fault ||
                   memcmp(now.phases, s_reported.phases, sizeof(now.phases)) != 0 ||
                   strcmp(now.reason, s_reported.reason) != 0;

    s_reported = now;
    s_reported_valid = true;
    return changed;
}
