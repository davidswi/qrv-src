/*
 * QRV Operating System: adaptation of QNX 6.4.1 for 64-bit RISC-V and x86_64.
 *
 * Original copyright:
 *     (c) 2008 QNX Software Systems Ltd. All rights reserved.
 *     SPDX-License-Identifier: QNX-QCL-2.0
 *
 * Modifications copyright:
 *     (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 *     SPDX-License-Identifier: Apache-2.0
 *
 * See the Licenses/ directory at the project top for license texts.
 */

#include "externs.h"
#include <sys/slog.h>
#include <unistd.h>

struct kerargs_trace_args {
    int ev_class;
    int ev_code;
    int iov_cnt;
    iov_t *iovs;
};

#if defined(CONFIG_INSTRUMENTATION)

/**
 * This function belongs in nano_trace as part of a generic filter function.
 * However, since there are no generic filter functions in place yet, and all
 * of the filtering is actually done in a hard coded fashion, we need to have
 * a migration path to this generic filter function.
 *
 * This function serves as the initial generic filter point for the process
 * manager events.  It will reject any events that it isn't configured for
 * initially, though eventually it should be configured to allow other
 * events to be emitted through this interface.
 *
 * Oh the woes of legacy code
 * Return 0 if the event can not be emitted
 */
//Stolen from nano_trace
#define _TRACE_CKH_EXE_EHB(e1, e2, a1, a2, a3)    \
    ((!(e1) || exe_event_h_buff(1, e1, a1, a2, a3)) && \
     (!(e2) || exe_event_h_buff(1, e2, a1, a2, a3)))

static int can_emit_event(uint32_t header, iov_t * iov, int *iovadjustedcount)
{
    int event_class = QRV_TRACE_GETEVENT_C(header);
    int event_code = QRV_TRACE_GETEVENT(header);

    switch (event_class) {
    case _TRACE_SYSTEM_C:
        switch (event_code) {
        case QRV_TRACE_SYS_PATHMGR:
        case QRV_TRACE_SYS_MMAP:
        case QRV_TRACE_SYS_MUNMAP:
        case QRV_TRACE_SYS_MAPNAME:
        case QRV_TRACE_SYS_SLOG:
            if (!(trace_masks.system_mask[event_code] & _TRACE_ENTER_SYSTEM)) {
                return 0;
            }
            //Non-wide mode may require a reduction in data emitted
            if (!(trace_masks.system_mask[event_code] & _TRACE_SYSTEM_ARG_WIDE)) {
                switch (event_code) {
                case QRV_TRACE_SYS_MMAP:  //Depend
                    if ((*iovadjustedcount) > 3) {
                        *iovadjustedcount = 3;
                    }
                    break;
                default:
                    break;
                }
            }
            //We only check the first bit of the data
            return _TRACE_CKH_EXE_EHB(trace_masks.class_system_ehd_p,
                                      trace_masks.system_ehd_p[event_code],
                                      header, GETIOVBASE(iov), (uint32_t) GETIOVLEN(iov));

        default:
            break;
        }
        break;

    default:
        break;
    }

    return 0;                   //The default is not to emit any event
}


void kerext_trace(void *data)
{
    struct kerargs_trace_args *kap = data;

    if (kap->iov_cnt > 0) {
        uint32_t header;
        int iovcnt;

        lock_kernel();

        iovcnt = kap->iov_cnt;
        header = _TRACE_MAKE_CODE(get_cpunum(), _TRACE_STRUCT_S, kap->ev_class, kap->ev_code);

        if (can_emit_event(header, kap->iovs, &iovcnt)) {
            add_trace_iovs(header, kap->iovs, (unsigned) iovcnt);
        }
    }

    SETKSTATUS(get_active_thread(get_cpunum()), 0);
}

int KerextAddTraceEventIOV(int ev_class, int ev_code, iov_t * iovs, int iovcnt)
{
    struct kerargs_trace_args args;

    args.ev_class = ev_class;
    args.ev_code = ev_code;
    args.iov_cnt = iovcnt;
    args.iovs = iovs;

    return (int) __Ring0(kerext_trace, (void *) &args);
}

int KerextAddTraceEvent(int ev_class, int ev_code, void *data, int datalen)
{
    iov_t iov[1];

    SETIOV(iov, data, datalen);

    return KerextAddTraceEventIOV(ev_class, ev_code, iov, 1);
}

#else

int KerextAddTraceEventIOV(int ev_class, int ev_code, iov_t * iovs, int iovlen)
{
    return 0;
}

int KerextAddTraceEvent(int ev_class, int ev_code, void *data, int datalen)
{
    return 0;
}

#endif

int KerextSlogf(int opcode, int severity, const char *fmt, ...)
{
    va_list ap;
    uint32_t buff[_TRACE_ROUND_UP(_TRACE_MAX_STR_SIZE) + 2];
    struct qtime_entry *qtp = SYSPAGE_ENTRY(qtime);
#ifdef CONFIG_INSTRUMENTATION
    uint32_t l;
    iov_t iov;
#endif

    va_start(ap, fmt);
#ifdef CONFIG_INSTRUMENTATION
    l = (uint32_t) kvsnprintf((char *) (buff + 2), sizeof(buff) - ((2 * sizeof(buff[0])) + 1), fmt, ap);
#else
    kvsnprintf((char *) (buff + 2), sizeof(buff) - ((2 * sizeof(buff[0])) + 1), fmt, ap);
#endif

#ifdef CONFIG_INSTRUMENTATION
    buff[0] = (uint32_t) opcode;
    buff[1] = (uint32_t) severity;
    SETIOV(&iov, buff, (2 * sizeof(unsigned)) + l + 1);

    if (KerextAmInKernel()) {
        add_trace_iovs(_TRACE_MAKE_CODE(get_cpunum(), _TRACE_STRUCT_S,
                                        _TRACE_SYSTEM_C, QRV_TRACE_SYS_SLOG), &iov, 1);
    } else {
        KerextAddTraceEventIOV(_TRACE_SYSTEM_C, QRV_TRACE_SYS_SLOG, &iov, 1);
    }
#endif
    if ((kopt.loglevel > 1) && (severity & _SLOG_TEXTBIT)) {
        uint64_t nsec;
        do {
            nsec = qtp->nsec;
        } while (nsec != qtp->nsec);
        kprintf("[%010d] KSLOG: 0x%x:0x%x:%s\n", (uint32_t) (nsec / 1000000), opcode, severity,
                (char *) (buff + 2));
    }
    va_end(ap);

    return 0;
}

#include "ksymtab.h"
EXPORT_SYMBOL(KerextSlogf);
EXPORT_SYMBOL(KerextAddTraceEventIOV);
EXPORT_SYMBOL(KerextAddTraceEvent);
