/*
 * fsm.c: ECE 361, Fall 2026, project 19 server room cooling
 *
 * Transition table, event construction, event promotion, name arrays, and
 * the LED/RGB/status encoders. See fsm.h for the D1-D8 decisions.
 *
 * Fixes applied after the scenario regression tests:
 *   (1) ELEVATED [EV_TEMP_COOLED] goes to STATE_NORMAL, not STATE_ELEVATED.
 *       Without this, ELEVATED cannot be left by cooling.
 *   (2) fsm_event_from checks RH_out before TEMP_COOLED, so a cool but
 *       humid tick emits EV_RH_OUT. This makes D5 literally true:
 *       ELEVATED exits only when temp < 26 AND RH is in band.
 *   (3) ELEVATED [EV_TEMP_OK] goes to STATE_ELEVATED, not STATE_NORMAL.
 *       EV_TEMP_OK fires in the 26.0..27.0 deadband with RH in band, and
 *       D5's 1.0 C hysteresis means the room stays ELEVATED there.
 *   (4) CRITICAL [EV_TEMP_OK] goes to STATE_ELEVATED, not STATE_NORMAL.
 *       A room that cools from CRITICAL straight into the deadband must
 *       step down to ELEVATED, not jump to NORMAL in one tick.
 */
#include <stddef.h>

#include "bits.h"
#include "fsm.h"
#include "iom361_r4.h"   /* for build_rgb_reg */

const transition_t fsm_table[FSM_N_STATES][FSM_N_EVENTS] = {
/* NORMAL */
 [STATE_NORMAL] = {
   [EV_TEMP_OK]       = { STATE_NORMAL,   A_NONE },
   [EV_TEMP_ELEVATED] = { STATE_ELEVATED, A_LEDS_AND_RGB },
   [EV_TEMP_CRITICAL] = { STATE_CRITICAL, A_LEDS_AND_RGB },
   [EV_TEMP_COOLED]   = { STATE_NORMAL,   A_NONE },
   [EV_RH_OK]         = { STATE_NORMAL,   A_NONE },
   [EV_RH_OUT]        = { STATE_ELEVATED, A_LEDS_AND_RGB },
   [EV_CRITICAL_60]   = { STATE_NORMAL,   A_NONE },
   [EV_ACK_AND_COOL]  = { STATE_NORMAL,   A_NONE } },

/* ELEVATED */
 [STATE_ELEVATED] = {
   [EV_TEMP_OK]       = { STATE_ELEVATED, A_LEDS_AND_RGB },   /* FIX (3) */
   [EV_TEMP_ELEVATED] = { STATE_ELEVATED, A_LEDS_AND_RGB },
   [EV_TEMP_CRITICAL] = { STATE_CRITICAL, A_LEDS_AND_RGB },
   [EV_TEMP_COOLED]   = { STATE_NORMAL,   A_LEDS_AND_RGB },   /* FIX (1) */
   [EV_RH_OK]         = { STATE_ELEVATED, A_LEDS_AND_RGB },
   [EV_RH_OUT]        = { STATE_ELEVATED, A_LEDS_AND_RGB },
   [EV_CRITICAL_60]   = { STATE_ELEVATED, A_LEDS_AND_RGB },
   [EV_ACK_AND_COOL]  = { STATE_ELEVATED, A_LEDS_AND_RGB } },

/* CRITICAL */
 [STATE_CRITICAL] = {
   [EV_TEMP_OK]       = { STATE_ELEVATED, A_LEDS_AND_RGB },   /* FIX (4) */
   [EV_TEMP_ELEVATED] = { STATE_ELEVATED, A_LEDS_AND_RGB },   /* D6 */
   [EV_TEMP_CRITICAL] = { STATE_CRITICAL, A_LEDS_AND_RGB },
   [EV_TEMP_COOLED]   = { STATE_ELEVATED, A_LEDS_AND_RGB },   /* D5 */
   [EV_RH_OK]         = { STATE_CRITICAL, A_LEDS_AND_RGB },   /* D2 */
   [EV_RH_OUT]        = { STATE_CRITICAL, A_LEDS_AND_RGB },   /* D2 */
   [EV_CRITICAL_60]   = { STATE_FAILOVER, A_LEDS_AND_RGB },
   [EV_ACK_AND_COOL]  = { STATE_CRITICAL, A_LEDS_AND_RGB } }, /* D1 */

/* FAILOVER */
 [STATE_FAILOVER] = {
   [EV_TEMP_OK]       = { STATE_FAILOVER, A_LEDS_AND_RGB },   /* D3 */
   [EV_TEMP_ELEVATED] = { STATE_FAILOVER, A_LEDS_AND_RGB },   /* D3 */
   [EV_TEMP_CRITICAL] = { STATE_FAILOVER, A_LEDS_AND_RGB },   /* D3/D7 */
   [EV_TEMP_COOLED]   = { STATE_FAILOVER, A_LEDS_AND_RGB },   /* D3 */
   [EV_RH_OK]         = { STATE_FAILOVER, A_LEDS_AND_RGB },   /* D3 */
   [EV_RH_OUT]        = { STATE_FAILOVER, A_LEDS_AND_RGB },   /* D3 */
   [EV_CRITICAL_60]   = { STATE_FAILOVER, A_LEDS_AND_RGB },   /* D7 */
   [EV_ACK_AND_COOL]  = { STATE_NORMAL,   A_LEDS_AND_RGB } }, /* D7: ACK + <27 */
};

fsm_state_t fsm_step(fsm_ctx_t *ctx, fsm_state_t current,
                     fsm_event_t event, fsm_action_t *action)
{
    transition_t t = fsm_table[current][event];

    if (action != NULL)
        *action = t.action;

    /* D8: counter counts consecutive ticks in CRITICAL. */
    if (t.next == STATE_CRITICAL) {
        ctx->ticks_in_critical = (current == STATE_CRITICAL)
                               ? ctx->ticks_in_critical + 1 : 1;
    } else {
        ctx->ticks_in_critical = 0;
    }

    return t.next;
}

fsm_event_t fsm_event_from(const reading_t *r,
                           uint32_t switches_now,
                           uint32_t switches_before)
{
    /* Press edge on ACK (bit 0): 0->1. */
    int ack_pressed = ((switches_now & 0x1u) != 0)
                   && ((switches_before & 0x1u) == 0);

    /* D4/D7: only ACK with temp < 27.0 in the same tick exits FAILOVER. */
    if (ack_pressed && r->temp_c < 27.0f)
        return EV_ACK_AND_COOL;

    /* Temperature takes precedence over humidity, except that RH_out
     * takes precedence over TEMP_COOLED, so ELEVATED cannot exit on a
     * cool-but-humid tick (D5). */
    if (r->temp_c >= 32.0f)
        return EV_TEMP_CRITICAL;
    if (r->temp_c >= 27.0f)
        return EV_TEMP_ELEVATED;
    if (r->rh_pct < 20.0f || r->rh_pct > 80.0f)
        return EV_RH_OUT;
    if (r->temp_c < 26.0f)
        return EV_TEMP_COOLED;
    return EV_TEMP_OK;
}

fsm_event_t fsm_event_resolve(const fsm_ctx_t *ctx, fsm_state_t current,
                              fsm_event_t event)
{
    if (current == STATE_CRITICAL
        && ctx->ticks_in_critical >= 60
        && event != EV_ACK_AND_COOL)
    {
        return EV_CRITICAL_60;
    }
    return event;
}

static const char *const state_names[FSM_N_STATES] = {
    [STATE_NORMAL]   = "NORMAL",
    [STATE_ELEVATED] = "ELEVATED",
    [STATE_CRITICAL] = "CRITICAL",
    [STATE_FAILOVER] = "FAILOVER",
};

static const char *const event_names[FSM_N_EVENTS] = {
    [EV_TEMP_OK]       = "TEMP_OK",
    [EV_TEMP_ELEVATED] = "TEMP_ELEVATED",
    [EV_TEMP_CRITICAL] = "TEMP_CRITICAL",
    [EV_TEMP_COOLED]   = "TEMP_COOLED",
    [EV_RH_OK]         = "RH_OK",
    [EV_RH_OUT]        = "RH_OUT",
    [EV_CRITICAL_60]   = "CRITICAL_60",
    [EV_ACK_AND_COOL]  = "ACK_AND_COOL",
};

static const char *const action_names[FSM_N_ACTIONS] = {
    [A_NONE]         = "NONE",
    [A_LEDS]         = "LEDS",
    [A_LEDS_AND_RGB] = "LEDS_AND_RGB",
};

const char *fsm_state_name(fsm_state_t s)
{
    if ((int)s < 0 || s >= FSM_N_STATES) return "?";
    return state_names[s];
}

const char *fsm_event_name(fsm_event_t e)
{
    if ((int)e < 0 || e >= FSM_N_EVENTS) return "?";
    return event_names[e];
}

const char *fsm_action_name(fsm_action_t a)
{
    if ((int)a < 0 || a >= FSM_N_ACTIONS) return "?";
    return action_names[a];
}

uint32_t fsm_leds_for_state(fsm_state_t s)
{
    /* bit 0 WARN, bit 1 ALARM, bit 2 BACKUP_REQUEST */
    switch (s) {
    case STATE_NORMAL:   return 0x0u;
    case STATE_ELEVATED: return 0x1u;
    case STATE_CRITICAL: return 0x2u;
    case STATE_FAILOVER: return 0x6u;
    default:             return 0x0u;
    }
}

uint32_t fsm_rgb_for_state(fsm_state_t s)
{
    switch (s) {
    case STATE_NORMAL:   return build_rgb_reg(1,   0, 255,   0); /* green  */
    case STATE_ELEVATED: return build_rgb_reg(1, 255, 255,   0); /* yellow */
    case STATE_CRITICAL: return build_rgb_reg(1, 255,   0,   0); /* red    */
    case STATE_FAILOVER: return build_rgb_reg(1,   0,   0, 255); /* blue   */
    default:             return build_rgb_reg(0,   0,   0,   0);
    }
}

uint32_t fsm_status_pack(fsm_state_t s)
{
    uint32_t w = 0;
    uint32_t leds = fsm_leds_for_state(s);

    w = set_field(w, 0, 2, (uint32_t) s);
    w = set_field(w, 2, 1, (leds >> 0) & 0x1u);
    w = set_field(w, 3, 1, (leds >> 1) & 0x1u);
    w = set_field(w, 4, 1, (leds >> 2) & 0x1u);
    w = set_field(w, 5, 1, (s == STATE_FAILOVER) ? 1u : 0u);
    return w;
}