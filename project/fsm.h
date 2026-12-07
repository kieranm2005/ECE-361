/*
 * fsm.h: ECE 361, Fall 2026, project 19 server room cooling
 *
 * Four states, eight events, one transition table. fsm_step is a pure
 * lookup; fsm_event_from builds the event from a reading and the switch
 * register; fsm_event_resolve promotes an event to EV_CRITICAL_60 when the
 * FSM has been in CRITICAL for 60 ticks. The tick counter lives in
 * fsm_ctx_t, owned by main.c; main.c allocates it but only fsm.c reads or
 * writes ticks_in_critical.
 *
 * Design decisions (see SPEC.md):
 *   D1 ACK outside FAILOVER is ignored.
 *   D2 RH out of band while CRITICAL stays CRITICAL.
 *   D3 Cooling below 27 C in FAILOVER, without ACK, stays FAILOVER.
 *   D4 ACK is a press (0->1 edge), not a level.
 *   D5 Hysteresis: ELEVATED exits below 26.0 C with RH in [20,80];
 *      CRITICAL exits below 31.0 C.
 *   D6 CRITICAL -> ELEVATED for 26.0 <= T < 31.0.
 *   D7 FAILOVER exits only on ACK with temp < 27.0 in the same tick
 *      (EV_ACK_AND_COOL); heat alone never exits FAILOVER.
 *   D8 The 60-tick counter resets on any transition out of CRITICAL.
 */
#ifndef FSM_H
#define FSM_H

#include <stdint.h>

#include "sensor.h"

typedef enum {
    STATE_NORMAL = 0,
    STATE_ELEVATED,
    STATE_CRITICAL,
    STATE_FAILOVER,
    FSM_N_STATES
} fsm_state_t;

typedef enum {
    EV_TEMP_OK = 0,       /* temp < 26.0 (or 26.0 <= temp < 27.0 with RH in band) */
    EV_TEMP_ELEVATED,     /* 27.0 <= temp < 31.0                          */
    EV_TEMP_CRITICAL,     /* temp >= 32.0                                 */
    EV_TEMP_COOLED,       /* temp < 26.0 with RH in band                  */
    EV_RH_OK,             /* 20.0 <= rh <= 80.0 (no temp event)           */
    EV_RH_OUT,            /* rh < 20.0 or rh > 80.0                       */
    EV_CRITICAL_60,       /* 60 consecutive ticks in CRITICAL             */
    EV_ACK_AND_COOL,      /* ACK edge AND temp < 27.0 in the same tick    */
    FSM_N_EVENTS
} fsm_event_t;

typedef enum {
    A_NONE = 0,
    A_LEDS,
    A_LEDS_AND_RGB,
    FSM_N_ACTIONS
} fsm_action_t;

typedef struct {
    fsm_state_t next;
    fsm_action_t action;
} transition_t;

extern const transition_t fsm_table[FSM_N_STATES][FSM_N_EVENTS];

/*
 * fsm_ctx_t: the FSM's tick bookkeeping.
 * Owned by main.c; main.c must never read ticks_in_critical.
 */
typedef struct {
    int ticks_in_critical;
} fsm_ctx_t;

fsm_state_t fsm_step(fsm_ctx_t *ctx, fsm_state_t current,
                     fsm_event_t event, fsm_action_t *action);

fsm_event_t fsm_event_from(const reading_t *r,
                           uint32_t switches_now,
                           uint32_t switches_before);

fsm_event_t fsm_event_resolve(const fsm_ctx_t *ctx, fsm_state_t current,
                              fsm_event_t event);

const char *fsm_state_name(fsm_state_t s);
const char *fsm_event_name(fsm_event_t e);
const char *fsm_action_name(fsm_action_t a);

uint32_t fsm_leds_for_state(fsm_state_t s);
uint32_t fsm_rgb_for_state(fsm_state_t s);
uint32_t fsm_status_pack(fsm_state_t s);

#endif /* FSM_H */