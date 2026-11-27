#ifndef BUTTON_LED_H
#define BUTTON_LED_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------- Configuration ---------------- */

#define BL_PHASE_COUNT      3

/* Phase inputs: 3.3V active high (internal pull-down is used) */
#define BL_PHASE1_PIN       25
#define BL_PHASE2_PIN       26
#define BL_PHASE3_PIN       27

/* Phase LEDs: GPIO -> 220-330 ohm resistor -> LED -> GND */
#define BL_LED1_PIN         16
#define BL_LED2_PIN         17
#define BL_LED3_PIN         18

/* Latching relay coils, through a transistor/driver with flyback diode */
#define BL_SET_PIN          19
#define BL_RESET_PIN        21
#define BL_COIL_ACTIVE_HIGH 1   /* set to 0 for active-LOW driver modules */

/* High when all three phases are healthy */
#define BL_PHASES_OK_PIN    22

/* Feedback from the relay/contactor: high = latched */
#define BL_FEEDBACK_PIN     33

/* ---------------- API ---------------- */

/* Configure all pins with every output off. Call once. */
void BL_init(void);

/* Raw (not debounced) inputs. index is 0..BL_PHASE_COUNT-1 */
bool BL_readPhase(int index);
bool BL_readFeedback(void);

/* Outputs */
void BL_setPhaseLed(int index, bool on);
void BL_setPhasesOk(bool on);
void BL_setSetCoil(bool on);
void BL_setResetCoil(bool on);

#ifdef __cplusplus
}
#endif

#endif /* BUTTON_LED_H */
