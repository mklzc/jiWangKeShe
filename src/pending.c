#include "dnsrelay.h"

PendingQuery *pending_find_by_id(PendingQuery *pending, u16 relay_id)
{
    int i;

    for (i = 0; i < MAX_PENDING; ++i) {
        if (pending[i].used && pending[i].relay_id == relay_id) {
            return &pending[i];
        }
    }

    return NULL;
}

PendingQuery *pending_alloc(PendingQuery *pending)
{
    int i;

    for (i = 0; i < MAX_PENDING; ++i) {
        if (!pending[i].used) {
            return &pending[i];
        }
    }

    return NULL;
}

void pending_cleanup(PendingQuery *pending)
{
    int i;
    time_t now = time(NULL);

    for (i = 0; i < MAX_PENDING; ++i) {
        if (pending[i].used && now - pending[i].sent_at > PENDING_TIMEOUT_SEC) {
            debug_log(DEBUG_BRIEF, "timeout: id=%u domain=%s\n",
                      pending[i].relay_id, pending[i].domain);
            pending[i].used = 0;
        }
    }
}

u16 pending_next_id(PendingQuery *pending, u16 *seed)
{
    u16 id;

    do {
        *seed = (u16)(*seed + 1);
        if (*seed == 0) {
            *seed = 1;
        }
        id = *seed;
    } while (pending_find_by_id(pending, id) != NULL);

    return id;
}
