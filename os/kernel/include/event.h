/*
 * QRV Operating System
 *
 * event.h — Memory class event types.
 *
 * Stripped down from the original QNX event.h: only memclass event types
 * remain. All mempart/schedpart event infrastructure has been removed
 * (APM is excluded from QRV-OS).
 */

#ifndef _EVENT_H_
#define _EVENT_H_

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

#include <stdint.h>
#include <limits.h>
#include <signal.h>
#include <stdbool.h>

/*
 * memclass_evttype_t
 *
 * Defines the set of events that can be registered with a memory class.
 */
typedef _Int32t evttype_t;

typedef evttype_t memclass_evttype_t;
typedef enum {
    memclass_evttype_t_INVALID = -1,

    /*  free and used crossings (total) */
    memclass_evttype_t_THRESHOLD_CROSS_TF_OVER,
    memclass_evttype_t_THRESHOLD_CROSS_TF_UNDER,
    memclass_evttype_t_THRESHOLD_CROSS_TU_OVER,
    memclass_evttype_t_THRESHOLD_CROSS_TU_UNDER,
    /*  free crossings (reserved and unreserved) */
    memclass_evttype_t_THRESHOLD_CROSS_RF_OVER,
    memclass_evttype_t_THRESHOLD_CROSS_RF_UNDER,
    memclass_evttype_t_THRESHOLD_CROSS_UF_OVER,
    memclass_evttype_t_THRESHOLD_CROSS_UF_UNDER,
    /*  used crossings (reserved and unreserved) */
    memclass_evttype_t_THRESHOLD_CROSS_RU_OVER,
    memclass_evttype_t_THRESHOLD_CROSS_RU_UNDER,
    memclass_evttype_t_THRESHOLD_CROSS_UU_OVER,
    memclass_evttype_t_THRESHOLD_CROSS_UU_UNDER,

    /*  free and used deltas (total) */
    memclass_evttype_t_DELTA_TF_INCR,
    memclass_evttype_t_DELTA_TF_DECR,
    memclass_evttype_t_DELTA_TU_INCR,
    memclass_evttype_t_DELTA_TU_DECR,
    /*  free deltas (reserved and unreserved) */
    memclass_evttype_t_DELTA_RF_INCR,
    memclass_evttype_t_DELTA_RF_DECR,
    memclass_evttype_t_DELTA_UF_INCR,
    memclass_evttype_t_DELTA_UF_DECR,
    /*  used deltas (reserved and unreserved) */
    memclass_evttype_t_DELTA_RU_INCR,
    memclass_evttype_t_DELTA_RU_DECR,
    memclass_evttype_t_DELTA_UU_INCR,
    memclass_evttype_t_DELTA_UU_DECR,

    /* memory class partition creation/destruction */
    memclass_evttype_t_PARTITION_CREATE,
    memclass_evttype_t_PARTITION_DESTROY,

    memclass_evttype_t_last,
    memclass_evttype_t_first = memclass_evttype_t_THRESHOLD_CROSS_TF_OVER,
} memclass_evttype_t_val;

/* convenience macros */
#define NUM_MEMCLASS_EVTTYPES       (memclass_evttype_t_last - memclass_evttype_t_first)
#define MEMCLASS_EVTYPE_IDX(etype)  ((etype) - memclass_evttype_t_first)

#endif /* _EVENT_H_ */
