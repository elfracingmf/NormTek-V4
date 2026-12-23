/* Experimental NormTek speaker prompts. Not part of the public module API. */
#ifndef APP_NORMVOICE_H
#define APP_NORMVOICE_H
#include <stdbool.h>
#include <stdint.h>
#include "app/keys.h"

typedef enum {
    NV_STARTUP, NV_ZERO, NV_ONE, NV_TWO, NV_THREE, NV_FOUR, NV_FIVE,
    NV_SIX, NV_SEVEN, NV_EIGHT, NV_NINE, NV_MENU, NV_EXIT, NV_UP,
    NV_DOWN, NV_AB, NV_VFO, NV_STAR, NV_HASH, NV_LIGHT, NV_SELECT,
    NV_LOCKED, NV_UNLOCKED, NV_BATTERY_LOW, NV_COUNT, NV_NONE = 255
} NormVoicePrompt_t;
#include "app/normvoice_bank.h"

#if NORMVOICE_BANK_READY
void NORMVOICE_Init(void);
void NORMVOICE_Request(NormVoicePrompt_t prompt);
void NORMVOICE_Cancel(void);
void NORMVOICE_Tick(bool allowed, uint16_t dt_ms);
bool NORMVOICE_Busy(void);
NormVoicePrompt_t NORMVOICE_Key(KEY_Code_t key);
#endif
#endif
