#include <Arduino.h>
#include "button_led.h"

static const int s_phasePins[BL_PHASE_COUNT] = {BL_PHASE1_PIN, BL_PHASE2_PIN, BL_PHASE3_PIN};
static const int s_ledPins[BL_PHASE_COUNT] = {BL_LED1_PIN, BL_LED2_PIN, BL_LED3_PIN};

static void write_coil(int pin, bool on)
{
#if BL_COIL_ACTIVE_HIGH
    digitalWrite(pin, on ? HIGH : LOW);
#else
    digitalWrite(pin, on ? LOW : HIGH);
#endif
}

void BL_init(void)
{
    /* Coils first, so they are de-energised as early as possible */
    pinMode(BL_SET_PIN, OUTPUT);
    pinMode(BL_RESET_PIN, OUTPUT);
    BL_setSetCoil(false);
    BL_setResetCoil(false);

    for (int i = 0; i < BL_PHASE_COUNT; i++) {
        pinMode(s_ledPins[i], OUTPUT);
        digitalWrite(s_ledPins[i], LOW);
        pinMode(s_phasePins[i], INPUT_PULLDOWN);
    }

    pinMode(BL_PHASES_OK_PIN, OUTPUT);
    digitalWrite(BL_PHASES_OK_PIN, LOW);

    pinMode(BL_FEEDBACK_PIN, INPUT_PULLDOWN);
}

bool BL_readPhase(int index) { return digitalRead(s_phasePins[index]) == HIGH; }
bool BL_readFeedback(void) { return digitalRead(BL_FEEDBACK_PIN) == HIGH; }

void BL_setPhaseLed(int index, bool on) { digitalWrite(s_ledPins[index], on ? HIGH : LOW); }
void BL_setPhasesOk(bool on) { digitalWrite(BL_PHASES_OK_PIN, on ? HIGH : LOW); }
void BL_setSetCoil(bool on) { write_coil(BL_SET_PIN, on); }
void BL_setResetCoil(bool on) { write_coil(BL_RESET_PIN, on); }
