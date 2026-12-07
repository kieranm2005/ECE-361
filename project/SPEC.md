# SPEC.md: project 19 server room cooling

Device type D: monitor and logger. Key K4, second structure S3, report Q6.

## 1. States

The four states are given by the project sheet.

| State | Meaning |
|---|---|
| NORMAL | within limits (initial state) |
| ELEVATED | warm, or humidity outside the band |
| CRITICAL | hot |
| FAILOVER | backup cooling requested, held until acknowledged |

## 2. Inputs and outputs

`iom361_initialize(1, 3, &rc)`: 1 switch, 3 LEDs.

| Bit | Switch | Kind | Meaning |
|---|---|---|---|
| 0 | ACK | press | Acknowledges FAILOVER |

| Bit | LED | On means |
|---|---|---|
| 0 | WARN | elevated |
| 1 | ALARM | critical or failover |
| 2 | BACKUP_REQUEST | backup cooling requested |

RGB color per state, via `build_rgb_reg(enable, red, green, blue)`:

| State | RGB |
|---|---|
| NORMAL | (1, 0, 255, 0) green |
| ELEVATED | (1, 255, 255, 0) yellow |
| CRITICAL | (1, 255, 0, 0) red |
| FAILOVER | (1, 0, 0, 255) blue |

## 3. Events

The events are the things the device reacts to. Each one is a level or a
press. A level event is re-evaluated every tick; a press event fires once,
on the 0-to-1 change of its switch bit.

| Event | Emitted when |
|---|---|
| EV_TEMP_OK | temp < 26.0 (or 26.0 <= temp < 27.0 with RH in band) |
| EV_TEMP_ELEVATED | 27.0 <= temp < 31.0 |
| EV_TEMP_CRITICAL | temp >= 32.0 |
| EV_TEMP_COOLED | temp < 26.0 with RH in band |
| EV_RH_OK | 20.0 <= rh <= 80.0 (no temp event) |
| EV_RH_OUT | rh < 20.0 or rh > 80.0 |
| EV_CRITICAL_60 | 60 consecutive ticks in CRITICAL (synthesized by fsm_event_resolve) |
| EV_ACK_AND_COOL | ACK press edge AND temp < 27.0 in the same tick |

Priority in `fsm_event_from`: ACK_AND_COOL > TEMP_CRITICAL > TEMP_ELEVATED > RH_OUT > TEMP_COOLED > TEMP_OK. RH_out sits above TEMP_COOLED so that ELEVATED cannot exit on a cool-but-humid tick; D5 requires both temp < 26 and RH in band.

## 4. Transition table

| State | Event | Next state | Action |
|---|---|---|---|
| NORMAL | TEMP_ELEVATED | ELEVATED | LEDs+RGB |
| NORMAL | TEMP_CRITICAL | CRITICAL | LEDs+RGB |
| NORMAL | RH_OUT | ELEVATED | LEDs+RGB |
| NORMAL | others | NORMAL | none |
| ELEVATED | TEMP_OK | ELEVATED | LEDs+RGB |
| ELEVATED | TEMP_COOLED | NORMAL | LEDs+RGB |
| ELEVATED | TEMP_CRITICAL | CRITICAL | LEDs+RGB |
| ELEVATED | others | ELEVATED | LEDs+RGB |
| CRITICAL | TEMP_OK | ELEVATED | LEDs+RGB |
| CRITICAL | TEMP_ELEVATED | ELEVATED | LEDs+RGB |
| CRITICAL | TEMP_COOLED | ELEVATED | LEDs+RGB |
| CRITICAL | CRITICAL_60 | FAILOVER | LEDs+RGB |
| CRITICAL | others | CRITICAL | LEDs+RGB |
| FAILOVER | ACK_AND_COOL | NORMAL | LEDs+RGB |
| FAILOVER | others | FAILOVER | LEDs+RGB |

## 5. State diagram

stateDiagram-v2
    [*] --> NORMAL

    NORMAL --> NORMAL : TEMP_OK<br/>TEMP_COOLED<br/>RH_OK<br/>CRITICAL_60<br/>ACK_AND_COOL
    NORMAL --> ELEVATED : TEMP_ELEVATED<br/>RH_OUT
    NORMAL --> CRITICAL : TEMP_CRITICAL

    ELEVATED --> ELEVATED : TEMP_OK<br/>TEMP_ELEVATED<br/>RH_OK<br/>RH_OUT<br/>CRITICAL_60<br/>ACK_AND_COOL
    ELEVATED --> NORMAL : TEMP_COOLED
    ELEVATED --> CRITICAL : TEMP_CRITICAL

    CRITICAL --> CRITICAL : TEMP_CRITICAL<br/>RH_OK<br/>RH_OUT<br/>ACK_AND_COOL
    CRITICAL --> ELEVATED : TEMP_ELEVATED<br/>TEMP_COOLED<br/>TEMP_OK
    CRITICAL --> FAILOVER : CRITICAL_60

    FAILOVER --> FAILOVER : TEMP_OK<br/>TEMP_ELEVATED<br/>TEMP_CRITICAL<br/>TEMP_COOLED<br/>RH_OK<br/>RH_OUT<br/>CRITICAL_60
    FAILOVER --> NORMAL : ACK_AND_COOL

## 6. Silent-rule decisions

| # | Decision |
|---|---|
| D1 | ACK outside FAILOVER is ignored. |
| D2 | RH out of band while CRITICAL holds CRITICAL (temperature dominates). A cool but humid tick emits `EV_RH_OUT`, and CRITICAL routes it to CRITICAL, so CRITICAL exits only when RH returns in band and a temp event fires; the ELEVATED staircase then takes over. |
| D3 | Cooling below 27 C during FAILOVER, without ACK, stays FAILOVER. |
| D4 | ACK is a press (0->1 edge), not a level. |
| D5 | Hysteresis: ELEVATED exits below 26.0 C with RH in [20,80]; CRITICAL exits below 31.0 C. |
| D6 | CRITICAL -> ELEVATED for 26.0 <= temp < 31.0. |
| D7 | FAILOVER exits only on ACK with temp < 27.0 in the same tick (EV_ACK_AND_COOL); heat alone never exits FAILOVER. |
| D8 | The 60-tick counter resets on any transition out of CRITICAL. |
| D9 | Equal keys in the store go right, mirroring hw08/bst.c; in-order gives equal-key records in tick order. |
| D10 | Status bits: state[1:0], WARN=2, ALARM=3, BACKUP_REQUEST=4, FAILOVER_UNACK=5, 31:6 zero. |
| D11 | A scenario's first data tick must be 0. |

## 7. record_t and duplicate keys

`record_t` holds the reading, the state at that moment, and the status word. The store is a binary search tree keyed by K4: relative humidity quantized to 1 %RH by truncation (`(int) rh`). 45.2 and 45.7 share a key; 46.0 does not.

Equal keys are common, because a 1 %RH bucket spans many readings. The tree puts smaller keys left and equal keys right. `record_compare` compares only the key; equality is handled by the tree's `>= 0` branch, not by the comparator.

Consequence: in-order traversal returns equal-key records in insertion (= tick) order. `store_find` returns the leftmost match, i.e. the earliest-tick record whose reading falls in the probe's RH bucket. `store_walk` visits every record, duplicates included, in (RH key, insertion) order.

## 8. Status word layout

| Bits | Field |
|---|---|
| 1:0 | state (NORMAL=0, ELEVATED=1, CRITICAL=2, FAILOVER=3) |
| 2 | WARN |
| 3 | ALARM |
| 4 | BACKUP_REQUEST |
| 5 | FAILOVER unacknowledged |
| 31:6 | zero |

Packed and unpacked with the HW1 helpers `set_field` and `get_field` in `bits.[ch]`.

## 9. Report definition

The report covers Q6: readings whose relative humidity was strictly outside the safe band 20 .. 80 %RH (20.0 and 80.0 themselves are in band, matching the FSM's EV_RH_OK condition). For each such reading in the store the report records

  - the reading's timestamp (`reading.t`, a `time_t`) as `first_tick` on the first match and `last_tick` on every match, so after the walk `last_tick` is the last match's timestamp;
  - a running count.

`report_first_last` returns these in a `report_summary_t`. When no reading matched, `first_tick` and `last_tick` are `(time_t)-1` and `count` is 0. `report_print` prints

    out-of-band humidity: N readings
    first: YYYY-MM-DD HH:MM:SS
    last:  YYYY-MM-DD HH:MM:SS

with both times in UTC, or the single line

    out-of-band humidity: never

when the condition never held.

## 10. Circular buffer vs a sorted array

The recent-history buffer (`aux.c`) is a fixed array of `AUX_CAPACITY = 60` readings with a head index and a count. `aux_add` writes at `(head + 1) % 60` and advances `head`, overwriting the oldest reading once the buffer is full: O(1) time, O(N) space, no allocation after `aux_create`. The alternative in the reading is a sorted array of the same 60 entries. Keeping it sorted makes `aux_get` O(1) by index, but `aux_add` becomes O(N): each new reading has to find its place among 60 entries and shift the later ones up. For a device that inserts one reading per tick and reads the buffer only when the report runs, the circular buffer's O(1) insert is the right trade: the O(N) scan the sorted array would pay happens every tick, while the O(N) walk the circular buffer pays to reconstruct oldest-to-newest happens only when a report is asked for.

## 11. 2038 Question

A 32-bit signed `time_t` overflows on 2038-01-19 at 03:14:07 UTC. A scenario with a `start` past that date would wrap to a large negative value at load time (the loader parses with `strtoll`, but casts the result to `time_t`). The trace printer and `report_print` would then hand a negative value to `gmtime`, which typically returns NULL; both functions print `<invalid time>` and the trace becomes unreadable.

Records would carry wrapped timestamps; `report_first_last` compares `time_t` values, so `first_tick` could end up after `last_tick`. The FSM would not notice: its 60-tick rule counts ticks, not seconds. The store's RH key is independent of time.

 The best "fix" is to refuse to build against a 32-bit `time_t`: a `_Static_assert(sizeof(time_t) >= 8, "requires 64-bit time_t")` in `main.c` will turn the failure into a compile-time error instead.

## 12. A critique of the states

The strongest problem with the given states is FAILOVER. It conflates two conditions — "backup cooling has been requested" and "the request has been acknowledged" — into one state, and the entry and exit rules make it possible to enter FAILOVER and be acknowledged within the same tick, in which case the state is invisible in the trace. Splitting it into REQUESTING and WAITING_FOR_ACK would make the semantics explicit at the cost of a fifth state.

A smaller problem is ELEVATED, which fires on temperature or humidity and exits only when both clear (D5). A room that is briefly warm-but-dry and briefly humid-but-cool moves through ELEVATED for two different reasons with the same LED, so the trace cannot tell the two apart without the temp and rh columns. CRITICAL is purely temperature-driven; a 99 %RH cool room never escalates beyond ELEVATED, even though condensation is a real risk. That is defensible for a "cooling" device but should be documented. 

What the given states do well: they keep the output side simple (three LEDs plus a state-colored RGB) and they give the report a clean enumeration. If I had another state I would split FAILOVER; otherwise I would keep the four.

## 13. Circular buffer vs an unrolled linked list

The recent-history buffer (`aux.c`) is a fixed array of `AUX_CAPACITY = 60`
readings with a head index and a count: `aux_add` writes at
`(head + 1) % 60`, advances `head`, and overwrites the oldest reading once
the buffer is full. An unrolled linked list with the same 60-reading budget
stores them in a few small nodes, each holding k readings plus a next
pointer, and a pointer to the tail (oldest) node. The trade is between
per-operation cost and per-record overhead. In the circular buffer,
`aux_add` is O(1) (one modulo, one store), `aux_get(i)` is O(1) (one
index subtraction plus a modulo), `aux_count` and `aux_is_full` are O(1),
and memory overhead is one `head`, one `count`, and a fixed array of 60
`reading_t` — a single `malloc`, no per-record pointer. In the unrolled
list, `aux_add` is O(1) at the tail when the tail node has room, and O(1)
amortized when it does not (allocate a new node, splice it after the tail,
advance the tail pointer); `aux_get(i)` is O(i/k) — up to 60/k nodes must
be walked, so a 60-reading list with k = 8 is 8 nodes, up to 8 walks; and
memory overhead is one next pointer plus one count per node plus the node
allocation bookkeeping — 8 pointers plus 8 counts for 60 readings, more
bytes per record than the circular buffer. For a device that inserts one
reading per tick and reads the buffer only when the report runs, the
circular buffer's O(1) add and O(1) index are the right trade: the
per-record pointer overhead of the unrolled list buys nothing here, because
the buffer never grows past 60 and the only access pattern is "the i-th
newest." The unrolled list would be the better choice if the buffer had to
grow to thousands of readings and be walked in insertion order with cache
locality in mind; that is not the access pattern this device has.
