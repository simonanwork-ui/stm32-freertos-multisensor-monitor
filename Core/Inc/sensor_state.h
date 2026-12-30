#ifndef SENSOR_STATE_H
#define SENSOR_STATE_H

#include "sensor_types.h"

static uint32_t FreshLimit(SensorType_t id)
{
    return id == SENSOR_DHT11 ? 2500U : 200U;
}

static void Expire(Snapshot *s, uint32_t now)
{
    unsigned i;
    for (i = 0; i < 2; ++i) {
        Reading *r = &s->source[i];
        if (now - r->lastValid > FreshLimit((SensorType_t)i)) r->valid = 0;
    }
}

static uint32_t TiltReason(float v, uint32_t high, uint32_t low, uint32_t old)
{
    if (v >= 35.0f) return high;
    if (v <= -35.0f) return low;
    if (v > 30.0f) return old & high;
    if (v < -30.0f) return old & low;
    return 0;
}

/* Single writer. Invalid/stale samples never clear latched reasons. */
static int Evaluate(Snapshot *s, const SensorData_t *m, uint32_t now)
{
    Reading *r = &s->source[m->type];
    uint32_t old = s->reason;
    r->seq = m->seq;
    r->valid = m->valid && now - m->tick <= FreshLimit(m->type);
    if (!r->valid) return 0;
    r->lastValid = m->tick;
    r->a = m->a;
    r->b = m->b;
    if (m->type == SENSOR_DHT11) {
        if (r->a >= 40.0f) s->reason |= TEMP_HIGH;
        if (r->a <= 38.0f) s->reason &= ~TEMP_HIGH;
    } else {
        s->reason = (old & TEMP_HIGH)
            | TiltReason(r->a, PITCH_HIGH, PITCH_LOW, old)
            | TiltReason(r->b, ROLL_HIGH, ROLL_LOW, old);
    }
    if (!old && s->reason) {
        ++s->warnCount;
        s->lastAlert = now;
        return 1;
    }
    return 0;
}
#endif
