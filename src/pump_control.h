#ifndef PUMP_CONTROL_H
#define PUMP_CONTROL_H

#include <stdbool.h>
#include "button_led.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------- Timing (milliseconds) ---------------- */
#define PUMP_PHASE_OK_MS        2000  /* phase stable high before it counts */
#define PUMP_PHASE_LOSS_MS      100   /* phase stable low before it is lost */
#define PUMP_FEEDBACK_MS        50    /* feedback debounce */
#define PUMP_PULSE_MS           200   /* SET / RESET coil pulse */
#define PUMP_VERIFY_MS          500   /* wait after a pulse, then check feedback */
#define PUMP_RESET_RETRIES      3

typedef enum {
    PUMP_CMD_INVALID = 0,
    PUMP_CMD_ON,
    PUMP_CMD_OFF
} pump_cmd_t;

typedef enum {
    PUMP_FAULT_NONE = 0,
    PUMP_FAULT_SET_FAILED,
    PUMP_FAULT_RESET_FAILED
} pump_fault_t;

typedef struct {
    bool latched;                 /* from the feedback input */
    bool phases[BL_PHASE_COUNT];  /* debounced */
    const char *reason;           /* what caused the last action */
    pump_fault_t fault;
    bool previous_latched;        /* state saved before this boot */
} pump_status_t;

/* Set up pins, load the saved state and send a RESET pulse. */
void pump_control_init(void);

/* Run the inputs and state machine. Call every loop; never blocks. */
void pump_control_update(void);

/**
 * @brief Ask for the pump to be switched on or off.
 * @param reason set to a short text explaining the decision.
 * @return true if the command passed the checks.
 */
bool pump_control_request(pump_cmd_t cmd, const char **reason);

void pump_control_get_status(pump_status_t *status);

/* true once each time the status differs from the last call */
bool pump_control_take_status_changed(void);

#ifdef __cplusplus
}
#endif

#endif /* PUMP_CONTROL_H */
