#include "debounce.h"

void debounce_init(debounce_t *db, bool initial_state)
{
    db->last_raw_state = initial_state;
    db->stable_state    = initial_state;
    db->last_change_ms  = 0u;
}

bool debounce_update(debounce_t *db, bool raw_state, uint32_t now_ms)
{
    if (raw_state != db->last_raw_state)
    {
        db->last_raw_state = raw_state;
        db->last_change_ms = now_ms;
        return false;
    }

    if (raw_state != db->stable_state)
    {
        uint32_t elapsed = now_ms - db->last_change_ms;
        if (elapsed >= DEBOUNCE_STABLE_MS)
        {
            db->stable_state = raw_state;
            return true; /* front stable détecté */
        }
    }

    return false;
}
