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

#if defined(CONFIG_INSTRUMENTATION)

#include <unistd.h>
#include "ker_call_tbl.h"

//
// syscall bits
//
// 15  14    13:12 11   10   9     8    7:0
// CEX IPCEX   ^   EXIT ARGS ENTER EXIT KERCALL
//             |
//            1 1 retval ENOERROR, use KSTATUS()
//            0 1 retval is ERRNO
//            0 0 not returnval
//
// States/arguments control macros
#define _TRACE_ENTERCALL(c,n) (c|=0x200)
#define _TRACE_EXITCALL(c)    (c&=~(0xf00|_TRACE_COMM_IPC_EXIT))
#define _TRACE_OUTSTATE(c)    (c|=(0x1<<8))
#define _TRACE_GETSTATE(c)    (((c)&0x300)>>8)
#define _TRACE_SETEXIT(c)     (c|=(0x1<<11))
#define _TRACE_GETEXIT(c)     ((c)&(0x1<<11))

#define _TRACE_TESTARGRET(c)  ((((c)->syscall&(0x3<<12))==(0x3<<12)))   /* kercall returned ENOERROR, KSTATUS() should be valid */
#define _TRACE_TESTARGSTAT(c) ((((c)->syscall&(0x3<<12))!=(0x1<<12)))   /* kercall returned ENOERROR or EOK */
#define _TRACE_TESTARGERR(c)  (!((c)->flags&QRV_FLG_THR_KERERR_SET)&&_TRACE_TESTARGSTAT(c)) /* kercall DIDN'T fail */
/*
 * Return the int retval for a trace entry.  KSTATUS() is uint64_t on
 * LP64; cast to int to unify the ternary type with the -1/0 literals
 * and to match the int storage at call sites.  Status codes fit in int.
 */
#define _TRACE_GETRETVAL(c)                                                 \
    (((c)->flags & QRV_FLG_THR_KERERR_SET) ? -1                             \
     : (_TRACE_TESTARGRET(c) ? (int)KSTATUS(c)                              \
        : (((c)->syscall & (0x3 << 12)) ? -1 : 0)))
#define _TRACE_SETRETSTAT(r,a) \
	r = (uint32_t)(*((int kdecl(*)(tThread*, void*))ker_call_table[num]))(a, (void*) kap); \
	if ((r)==(uint32_t)ENOERROR) { \
		(a)->syscall |= (int32_t)(0x3U<<12); \
	} else if (r) { \
		(a)->syscall |= (int32_t)(0x1U<<12); \
		(a)->syscall &= (int32_t)~(0x1U<<13); \
	} else { \
		(a)->syscall &= (int32_t)~(0x3U<<12); \
	}

// Emitting macro definitions used/valid only within
// intercepting ker-call macro-functions: F-fast, W-wide.
// Explicit (uint32_t) casts absorb the many ad-hoc conversions at
// call sites (pid_t, int tid+1, si_signo/si_code, rcvid, etc.) where
// the value fits a trace slot but triggers -Wsign-conversion when
// bare.  This is the trace-format boundary; no semantic change.
#define _TRACE_IN_F_0PTR(n,a,b)                                             \
    return _trace_emit_in_f(act, kap, (uint32_t)(n),                        \
                            (uint32_t)(a), (uint32_t)(b))
#define _TRACE_IN_W_0PTR(n,R,S)                                             \
    return _trace_emit_in_w(act, kap, (uint32_t)(n),                        \
                            (R), (uint32_t)(S))
#define _TRACE_IN_F_1PTR(n,a,b,p)                                           \
    (void) _TRACE_VER_PTR(p);                                               \
    return _trace_emit_in_f(act, kap, (uint32_t)(n),                        \
                            (uint32_t)(a), (uint32_t)(b))
#define _TRACE_IN_W_1PTR(n,R,S,p)                                           \
    (void) _TRACE_VER_PTR(p);                                               \
    return _trace_emit_in_w(act, kap, (uint32_t)(n),                        \
                            (R), (uint32_t)(S))
#define _TRACE_IN_F_2PTR(n,a,b,p,q)                                         \
    (void) _TRACE_VER_PTR(p);                                               \
    (void) _TRACE_VER_PTR(q);                                               \
    return _trace_emit_in_f(act, kap, (uint32_t)(n),                        \
                            (uint32_t)(a), (uint32_t)(b))
#define _TRACE_IN_W_2PTR(n,R,S,p,q)                                         \
    (void) _TRACE_VER_PTR(p);                                               \
    (void) _TRACE_VER_PTR(q);                                               \
    return _trace_emit_in_w(act, kap, (uint32_t)(n),                        \
                            (R), (uint32_t)(S))
#define _TRACE_OUT_W(n,R,S)                                                 \
    _trace_emit_out_w(act, (int)(n), (R), (uint32_t)(S));
#define _TRACE_OUT_F(n,r)                                                   \
    _trace_emit_out_f(act, (uint32_t)(n),                                   \
                      _TRACE_TESTARGERR(act) ? (uint32_t)(r) : 0U)

// Other supporting macro definitions
#define _TRACE_CHK_PTID(a,n)    (!trace_masks.ker_call_pid[n] ||                   \
                                 (trace_masks.ker_call_pid[n] ==                   \
                                     (uint32_t)_TRACE_DER_PTR((a)->process,pid) && \
                                  (!trace_masks.ker_call_tid[n] ||                 \
                                   trace_masks.ker_call_tid[n] ==                  \
                                     ((uint32_t)(a)->tid+1))))
#define _TRACE_CHK_ENTRY(a,m,n) (m&trace_masks.ker_call_masks[n]&&_TRACE_CHK_PTID(a,n))
#define _TRACE_IN_BOUNDARY(thp, p, size)	(WITHIN_BOUNDARY((uintptr_t)(p),(uintptr_t)(p)+(size),(thp)->process->boundary_addr))
#define _TRACE_EXE_PTR(p)       ((*(int*)(p))=(*(int*)(p)))
#define _TRACE_VER_PTR(p)       ((p)?(_TRACE_EXE_PTR(p),(p)):NULL)
#define _TRACE_PARTS(n)           (((int32_t)(n) < 0) ? 1u : (uint32_t)(n))

// Supporting function definitions and structures
static void fill_12B_IOV(tThread * thp, iov_t * msg, int32_t parts, uint32_t * out_buff)
{
    if (msg) {
        uint32_t len;
        void *buff;

        if (parts < 0) {
            len = (uint32_t)(-parts);
            buff = msg;
        } else if (parts) {
            len = (uint32_t) GETIOVLEN(msg);
            buff = GETIOVBASE(msg);
        } else {
            (void) memset((void *) out_buff, 0, (size_t) 12);

            return;
        }
        if (!_TRACE_IN_BOUNDARY(thp, buff, len)) {
            (void) memset((void *) out_buff, 0, (size_t) 12);
            return;
        }
        if (len > 12) {
            (void) memcpy((void *) out_buff, buff, (size_t) 12);
        } else {
            (void) memset((void *) out_buff, 0, (size_t) 12);
            (void) memcpy((void *) out_buff, buff, (size_t) len);
        }
    } else {
        (void) memset((void *) out_buff, 0, (size_t) 12);
    }

    return;
}

static uint32_t read_4B_IOV(tThread * thp, iov_t * msg, int32_t parts)
{
    if (msg) {
        uint32_t len;
        void *buff;

        if (parts < 0) {
            len = (uint32_t)(-parts);
            buff = msg;
        } else if (parts) {
            len = (uint32_t) GETIOVLEN(msg);
            buff = GETIOVBASE(msg);
            if (buff == NULL)
                return 0;
        } else {
            return 0;
        }
        if (!_TRACE_IN_BOUNDARY(thp, buff, len)) {
            return 0;
        }
        if (len > 4) {
            (void) memcpy((void *) (&len), buff, (size_t) 4);
        } else {
            (void) memcpy((void *) (&len), buff, (size_t) len);
        }

        return (len);
    } else {
        return 0;
    }
}

static void fill_52B_msg_info(tThread * thp, struct _msg_info *info_p, uint32_t * out_buff)
{
    if (info_p && _TRACE_IN_BOUNDARY(thp, info_p, sizeof *info_p)) {
        (void) memcpy((void *) out_buff, (void *) info_p, offsetof(struct _msg_info, priority)
            );
        out_buff[10] = (uint32_t) info_p->priority;
        out_buff[11] = (uint32_t) info_p->flags;
        out_buff[12] = (uint32_t) info_p->reserved;
    } else {
        (void) memset((void *) out_buff, 0, (size_t) 52);
    }

    return;
}

static void fill_16B_itimer(tThread * thp, struct _itimer *it_p, uint32_t * out_buff)
{
    if (it_p && _TRACE_IN_BOUNDARY(thp, it_p, sizeof(*it_p))) {
        out_buff[0] = _TRACE_SEC(it_p->nsec);
        out_buff[1] = _TRACE_NSEC(it_p->nsec);
        out_buff[2] = _TRACE_SEC(it_p->interval_nsec);
        out_buff[3] = _TRACE_NSEC(it_p->interval_nsec);
    } else {
        (void) memset((void *) out_buff, 0, 4 * sizeof(uint32_t));
    }

    return;
}

static void fill_8B_sync_t(tThread * thp, sync_t * s_p, uint32_t * out_buff)
{
    if (s_p && _TRACE_IN_BOUNDARY(thp, s_p, sizeof(*s_p))) {
        out_buff[0] = (uint32_t) s_p->count;
        out_buff[1] = (uint32_t) s_p->owner;
    } else {
        out_buff[0] = 0;
        out_buff[1] = 0;
    }

    return;
}

static void fill_mem(tThread * thp, void *d, const void *s, size_t l)
{
    if (s && _TRACE_IN_BOUNDARY(thp, s, l)) {
        (void) memcpy(d, s, l);
    } else {
        (void) memset(d, 0, l);
    }

    return;
}

static int _trace_emit_in_f(tThread * act, void *kap, uint32_t num, uint32_t arg_1, uint32_t arg_2)
{
    uint32_t h_r_v = 1;

    _TRACE_ENTERCALL(act->syscall, num);
    if (_TRACE_GETSTATE(act->syscall) == 2 && _TRACE_CHK_ENTRY(act, _TRACE_ENTER_CALL, num)) {
        uint32_t header = _TRACE_MAKE_CODE(get_cpunum(),
                                           _TRACE_STRUCT_S,
                                           _TRACE_KER_CALL_C,
                                           num);

        if (trace_masks.class_ker_call_enter_ehd_p) {
            h_r_v = exe_pt_event_h(trace_masks.class_ker_call_enter_ehd_p,
                                   header,
                                   _TRACE_DER_PTR(act->process, pid), act->tid + 1, arg_1, arg_2);
        }
        if (trace_masks.ker_call_enter_ehd_p[num] && h_r_v) {
            h_r_v = h_r_v && exe_pt_event_h(trace_masks.ker_call_enter_ehd_p[num],
                                            header,
                                            _TRACE_DER_PTR(act->process, pid),
                                            act->tid + 1, arg_1, arg_2);
        }
        if (h_r_v) {
            (void) add_trace_event(header, 0, arg_1, arg_2);
        }
    }
    if (h_r_v == 2)
        _TRACE_SETEXIT(act->syscall);
    _TRACE_OUTSTATE(act->syscall);
    _TRACE_SETRETSTAT(h_r_v, act);

    return (int) h_r_v;
}

static void _trace_emit_out_f(tThread * act, uint32_t num, uint32_t arg_2)
{
    uint32_t h_r_v = 1;
    uint32_t arg_1 = (uint32_t) _TRACE_GETRETVAL(act);
    uint32_t header = _TRACE_MAKE_CODE(get_cpunum(),
                                       _TRACE_STRUCT_S,
                                       _TRACE_KER_CALL_C,
                                       _TRACE_MAX_KER_CALL_NUM + num);

    if (!_TRACE_TESTARGERR(act)) {
        arg_2 = (uint32_t)KSTATUS(act);
    }

    if (trace_masks.class_ker_call_exit_ehd_p && !_TRACE_GETEXIT(act->syscall)) {
        h_r_v = exe_pt_event_h(trace_masks.class_ker_call_exit_ehd_p,
                               header,
                               _TRACE_DER_PTR(act->process, pid), act->tid + 1, arg_1, arg_2);
    }
    if (trace_masks.ker_call_exit_ehd_p[num] && !_TRACE_GETEXIT(act->syscall) && h_r_v) {
        h_r_v = h_r_v && exe_pt_event_h(trace_masks.ker_call_exit_ehd_p[num],
                                        header,
                                        _TRACE_DER_PTR(act->process, pid),
                                        act->tid + 1, arg_1, arg_2);
    }
    if (h_r_v) {
        (void) add_trace_event(header, 0, arg_1, arg_2);
    }

    return;
}

static int _trace_emit_in_w(tThread * act, void *kap, uint32_t num, uint32_t * arg_arr, uint32_t len)
{
    uint32_t h_r_v = 1;

    _TRACE_ENTERCALL(act->syscall, num);
    if (_TRACE_GETSTATE(act->syscall) == 2 && _TRACE_CHK_ENTRY(act, _TRACE_ENTER_CALL, num)) {
        uint32_t header = _TRACE_MAKE_CODE(get_cpunum(),
                                            0,
                                           _TRACE_KER_CALL_C,
                                           num);

        if (trace_masks.class_ker_call_enter_ehd_p) {
            h_r_v = exe_pt_event_h_buff(trace_masks.class_ker_call_enter_ehd_p,
                                        header,
                                        _TRACE_DER_PTR(act->process, pid),
                                        act->tid + 1, (void *) arg_arr, sizeof(uint32_t) * len);
        }
        if (trace_masks.ker_call_enter_ehd_p[num] && h_r_v) {
            h_r_v = h_r_v && exe_pt_event_h_buff(trace_masks.ker_call_enter_ehd_p[num],
                                                 header,
                                                 _TRACE_DER_PTR(act->process, pid),
                                                 act->tid + 1,
                                                 (void *) arg_arr, sizeof(uint32_t) * len);
        }
        if (h_r_v) {
            add_trace_buffer(header, arg_arr, len);
        }
    }
    if (h_r_v == 2)
        _TRACE_SETEXIT(act->syscall);
    _TRACE_OUTSTATE(act->syscall);
    _TRACE_SETRETSTAT(h_r_v, act);

    return (int) h_r_v;
}

static void _trace_emit_out_w(tThread * act, int num, uint32_t * arg_arr, uint32_t len)
{
    uint32_t h_r_v = 1;
    uint32_t header = _TRACE_MAKE_CODE(get_cpunum(),
                                        0,
                                       _TRACE_KER_CALL_C,
                                       _TRACE_MAX_KER_CALL_NUM + num);

    arg_arr[0] = (uint32_t)_TRACE_GETRETVAL(act);
    if (!_TRACE_TESTARGERR(act)) {
        arg_arr[1] = (uint32_t)KSTATUS(act);
        len = 2;
    }
    if (trace_masks.class_ker_call_exit_ehd_p && !_TRACE_GETEXIT(act->syscall)) {
        h_r_v = exe_pt_event_h_buff(trace_masks.class_ker_call_exit_ehd_p,
                                    header,
                                    _TRACE_DER_PTR(act->process, pid),
                                    act->tid + 1, (void *) arg_arr, sizeof(uint32_t) * len);
    }
    if (trace_masks.ker_call_exit_ehd_p[num] && !_TRACE_GETEXIT(act->syscall) && h_r_v) {
        h_r_v = h_r_v && exe_pt_event_h_buff(trace_masks.ker_call_exit_ehd_p[num],
                                             header,
                                             _TRACE_DER_PTR(act->process, pid),
                                             act->tid + 1,
                                             (void *) arg_arr, sizeof(uint32_t) * len);
    }
    if (h_r_v) {
        add_trace_buffer(header, arg_arr, len);
    }

    return;
}

static void xfer_trace_fault_handler(tThread * act, CPU_REGISTERS * regs, unsigned flags)
{
    _TRACE_OUT_F(_TRACE_GETSYSCALL(act->syscall), 0);
    _TRACE_EXITCALL(act->syscall);
    __ker_exit();
}

const static struct fault_handlers xfer_trace_str_fault_handler = {
    xfer_trace_fault_handler, NULL
};

// Intercepting ker-call macro-functions. For efficiency
// reasons, the following assumptions have been made:
//
//       i) sizeof(int)      == sizeof(_int32)  == 4
//      ii) sizeof(unsigned) == sizeof(_uint32) == 4
//

int kdecl _trace_ker_empty(tThread * act, struct kerargs_null *kap)
{
    unsigned n = (unsigned) KTYPE(act);

    _TRACE_IN_F_0PTR(n, 0, 0);
}

int kdecl _trace_ker_trace_event(tThread * act, struct kerargs_trace_event *kap)
{
    uint32_t len;

    /* inserting user trace events shouldn't show the kernel entry/exit */
    switch (_TRACE_GET_FLAG(*((unsigned *) kap->data))) {
    case _TRACE_GET_FLAG(QRV_TRACE_INSERTSCLASSEVENT):
    case _TRACE_GET_FLAG(QRV_TRACE_INSERTCCLASSEVENT):
    case _TRACE_GET_FLAG(QRV_TRACE_INSERTSUSEREVENT):
    case _TRACE_GET_FLAG(QRV_TRACE_INSERTCUSEREVENT):
    case _TRACE_GET_FLAG(QRV_TRACE_INSERTUSRSTREVENT):
    case _TRACE_GET_FLAG(QRV_TRACE_INSERTEVENT):
        return ker_trace_event(act, kap);
    default:
        break;
    }

    if (kap->data) {
        len = *kap->data >> 28;
    } else {
        len = 0;
    }

    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_TRACE_EVENT]) {
        uint32_t arg_arr[10];

        if (len > 0) {
            len = min(len, NUM_ELTS(arg_arr));
            memcpy(&arg_arr[0], kap->data, len * sizeof(uint32_t));
        }

        _TRACE_IN_W_0PTR(__KER_TRACE_EVENT, arg_arr, len);
    } else {
        uint32_t arg_1 = 0;
        uint32_t arg_2 = 0;

        if (len > 1) {
            arg_1 = *kap->data;
            arg_2 = *(kap->data + 1);
        } else if (len) {
            arg_1 = *kap->data;
        }
        _TRACE_IN_F_0PTR(__KER_TRACE_EVENT, arg_1, arg_2);
    }
}

int kdecl _trace_ker_ring0(tThread * act, struct kerargs_ring0 *kap)
{
    return ker_ring0(act, kap);
}

int kdecl _trace_ker_sys_cpupage_get(tThread * act, struct kerargs_sys_cpupage_get *kap)
{
    _TRACE_IN_F_0PTR(__KER_SYS_CPUPAGE_GET, kap->index, 0);
}

int kdecl _trace_ker_sys_cpupage_set(tThread * act, struct kerargs_sys_cpupage_set *kap)
{
    _TRACE_IN_F_0PTR(__KER_SYS_CPUPAGE_SET, kap->index, kap->value);
}

int kdecl _trace_ker_msg_current(tThread * act, struct kerargs_msg_current *kap)
{
    _TRACE_IN_F_0PTR(__KER_MSG_CURRENT, kap->rcvid, 0);
}

int kdecl _trace_ker_msg_sendv(tThread * act, struct kerargs_msg_sendv *kap)
{
    unsigned n = (unsigned) KTYPE(act);

    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[n]) {
        uint32_t arg_arr[6];

        arg_arr[0] = kap->coid;
        arg_arr[1] = _TRACE_PARTS(kap->sparts);
        arg_arr[2] = _TRACE_PARTS(kap->rparts);

        fill_12B_IOV(act, kap->smsg, kap->sparts, (arg_arr + 3));
        _TRACE_IN_W_0PTR(n, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_IN_F_0PTR(n, kap->coid, read_4B_IOV(act, kap->smsg, kap->sparts));
    }
}

int kdecl _trace_ker_msg_error(tThread * act, struct kerargs_msg_error *kap)
{
    _TRACE_IN_F_0PTR(__KER_MSG_ERROR, kap->rcvid, kap->err);
}

int kdecl _trace_ker_msg_receivev(tThread * act, struct kerargs_msg_receivev *kap)
{
    unsigned n = (unsigned) KTYPE(act);

    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[n]) {
        _TRACE_IN_F_2PTR(n, kap->chid, _TRACE_PARTS(kap->rparts), kap->rmsg, kap->info);
    } else {
        _TRACE_IN_F_1PTR(n, kap->chid, _TRACE_PARTS(kap->rparts), kap->rmsg);
    }
}

int kdecl _trace_ker_msg_replyv(tThread * act, struct kerargs_msg_replyv *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_MSG_REPLYV]) {
        uint32_t arg_arr[6];

        arg_arr[0] = (uint32_t) kap->rcvid;
        arg_arr[1] = _TRACE_PARTS(kap->sparts);
        arg_arr[2] = (uint32_t) kap->status;

        fill_12B_IOV(act, kap->smsg, kap->sparts, (arg_arr + 3));
        _TRACE_IN_W_0PTR(__KER_MSG_REPLYV, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_IN_F_0PTR(__KER_MSG_REPLYV, kap->rcvid, kap->status);
    }
}

int kdecl _trace_ker_msg_readv(tThread * act, struct kerargs_msg_readv *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_MSG_READV]) {
        uint32_t arg_arr[4];

        arg_arr[0] = (uint32_t) kap->rcvid;
        arg_arr[1] = TRACE_PTR_LOW32(kap->rmsg);
        arg_arr[2] = (uint32_t) _TRACE_PARTS(kap->rparts);
        arg_arr[3] = (uint32_t) kap->offset;

        _TRACE_IN_W_1PTR(__KER_MSG_READV, arg_arr, NUM_ELTS(arg_arr), kap->rmsg);
    } else {
        _TRACE_IN_F_1PTR(__KER_MSG_READV, kap->rcvid, kap->offset, kap->rmsg);
    }
}

int kdecl _trace_ker_msg_writev(tThread * act, struct kerargs_msg_writev *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_MSG_WRITEV]) {
        uint32_t arg_arr[6];

        arg_arr[0] = (uint32_t) kap->rcvid;
        arg_arr[1] = _TRACE_PARTS(kap->sparts);
        arg_arr[2] = kap->offset;

        fill_12B_IOV(act, kap->smsg, kap->sparts, (arg_arr + 3));
        _TRACE_IN_W_0PTR(__KER_MSG_WRITEV, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_IN_F_0PTR(__KER_MSG_WRITEV, kap->rcvid, kap->offset);
    }
}

int kdecl _trace_ker_msg_readwritev(tThread * act, struct kerargs_msg_readwritev *kap)
{
    _TRACE_IN_F_0PTR(__KER_MSG_READWRITEV, kap->src_rcvid, kap->dst_rcvid);
}

int kdecl _trace_ker_msg_info(tThread * act, struct kerargs_msg_info *kap)
{
    _TRACE_IN_F_1PTR(__KER_MSG_INFO, kap->rcvid, TRACE_PTR_LOW32(kap->info), kap->info);
}

int kdecl _trace_ker_msg_sendpulse(tThread * act, struct kerargs_msg_sendpulse *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_MSG_SEND_PULSE]) {
        uint32_t arg_arr[4];

        arg_arr[0] = (uint32_t) kap->coid;
        arg_arr[1] = (uint32_t) kap->priority;
        arg_arr[2] = (uint32_t) kap->code;
        arg_arr[3] = (uint32_t) kap->value;

        _TRACE_IN_W_0PTR(__KER_MSG_SEND_PULSE, arg_arr, 4);
    } else {
        _TRACE_IN_F_0PTR(__KER_MSG_SEND_PULSE, kap->coid, kap->code);
    }
}

int kdecl _trace_ker_msg_deliver_event(tThread * act, struct kerargs_msg_deliver_event *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_MSG_DELIVER_EVENT]) {
        uint32_t arg_arr[1 + _TRACE_ROUND_UP(sizeof(struct sigevent))];

        arg_arr[0] = (uint32_t) kap->rcvid;
        fill_mem(act, (void *) (arg_arr + 1), (void *) kap->event, sizeof(struct sigevent));
        _TRACE_IN_W_0PTR(__KER_MSG_DELIVER_EVENT, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_IN_F_0PTR
            (__KER_MSG_DELIVER_EVENT,
             (uint32_t) kap->rcvid, _TRACE_DER_PTR(kap->event, sigev_notify)
            );
    }
}

int kdecl _trace_ker_msg_keydata(tThread * act, struct kerargs_msg_keydata *kap)
{
    _TRACE_IN_F_1PTR(__KER_MSG_KEYDATA, kap->rcvid, kap->op, kap->newkey);
}

int kdecl _trace_ker_msg_readiov(tThread * act, struct kerargs_msg_readiov *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_MSG_READIOV]) {
        uint32_t arg_arr[4];

        arg_arr[0] = (uint32_t) kap->rcvid;
        arg_arr[1] = (uint32_t) kap->parts;
        arg_arr[2] = kap->offset;
        arg_arr[3] = kap->flags;

        _TRACE_IN_W_1PTR(__KER_MSG_READIOV, arg_arr, NUM_ELTS(arg_arr), kap->iov);
    } else {
        _TRACE_IN_F_1PTR(__KER_MSG_READIOV, kap->rcvid, kap->offset, kap->iov);
    }
}

int kdecl _trace_ker_msg_verify_event(tThread * act, struct kerargs_msg_verify_event *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_MSG_VERIFY_EVENT]) {
        uint32_t arg_arr[1 + _TRACE_ROUND_UP(sizeof(struct sigevent))];

        arg_arr[0] = (uint32_t) kap->rcvid;

        fill_mem(act, (void *) (arg_arr + 1), (void *) kap->event, sizeof(struct sigevent));
        _TRACE_IN_W_0PTR(__KER_MSG_VERIFY_EVENT, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_IN_F_0PTR
            (__KER_MSG_VERIFY_EVENT, (uint32_t) kap->rcvid, _TRACE_DER_PTR(kap->event, sigev_notify)
            );
    }
}

/* Signal tracing functions removed — signal subsystem eliminated */

int kdecl _trace_ker_channel_create(tThread * act, struct kerargs_channel_create *kap)
{
    _TRACE_IN_F_0PTR(__KER_CHANNEL_CREATE, kap->flags, 0);
}

int kdecl _trace_ker_channel_destroy(tThread * act, struct kerargs_channel_destroy *kap)
{
    _TRACE_IN_F_0PTR(__KER_CHANNEL_DESTROY, kap->chid, 0);
}

int kdecl _trace_ker_channel_connect_attrs(tThread * act, struct kerargs_channel_connect_attr *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_CHANCON_ATTR]) {
        uint32_t arg_arr[2 + _TRACE_ROUND_UP(sizeof(union _channel_connect_attr))];

        arg_arr[0] = (uint32_t) kap->id;
        arg_arr[1] = (uint32_t) kap->flags;

        if (kap->new_attrs) {
            fill_mem(act, (void *) (arg_arr + 2), (void *) kap->new_attrs,
                     sizeof(union _channel_connect_attr));
        } else {
            memset((void *) (arg_arr + 2), 0, sizeof(union _channel_connect_attr));
        }
        _TRACE_IN_W_0PTR(__KER_CHANCON_ATTR, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_IN_F_0PTR(__KER_CHANCON_ATTR, kap->id, kap->flags);
    }
}

int kdecl _trace_ker_connect_attach(tThread * act, struct kerargs_connect_attach *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_CONNECT_ATTACH]) {
        uint32_t arg_arr[5];

        arg_arr[0] = kap->nd;
        arg_arr[1] = (uint32_t) kap->pid;
        arg_arr[2] = (uint32_t) kap->chid;
        arg_arr[3] = (uint32_t) kap->index;
        arg_arr[4] = (uint32_t) kap->flags;

        _TRACE_IN_W_0PTR(__KER_CONNECT_ATTACH, arg_arr, 5);
    } else {
        _TRACE_IN_F_0PTR(__KER_CONNECT_ATTACH, kap->nd, kap->pid);
    }
}

int kdecl _trace_ker_connect_detach(tThread * act, struct kerargs_connect_detach *kap)
{
    _TRACE_IN_F_0PTR(__KER_CONNECT_DETACH, kap->coid, 0);
}

int kdecl _trace_ker_connect_server_info(tThread * act, struct kerargs_connect_server_info *kap)
{
    _TRACE_IN_F_1PTR(__KER_CONNECT_SERVER_INFO, kap->pid, kap->coid, kap->info);
}

int kdecl _trace_ker_connect_client_info(tThread * act, struct kerargs_connect_client_info *kap)
{
    _TRACE_IN_F_1PTR(__KER_CONNECT_CLIENT_INFO, kap->scoid, kap->ngroups, kap->info);
}

int kdecl _trace_ker_connect_flags(tThread * act, struct kerargs_connect_flags *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_CONNECT_FLAGS]) {
        uint32_t arg_arr[4];

        arg_arr[0] = (uint32_t) kap->pid;
        arg_arr[1] = (uint32_t) kap->coid;
        arg_arr[2] = (uint32_t) kap->mask;
        arg_arr[3] = (uint32_t) kap->bits;

        _TRACE_IN_W_0PTR(__KER_CONNECT_FLAGS, arg_arr, 4);
    } else {
        _TRACE_IN_F_0PTR(__KER_CONNECT_FLAGS, kap->coid, kap->bits);
    }
}

int kdecl _trace_ker_thread_create(tThread * act, struct kerargs_thread_create *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_THREAD_CREATE]) {
        uint32_t arg_arr[3 + _TRACE_ROUND_UP(sizeof(struct _thread_attr))];

        arg_arr[0] = (uint32_t) kap->pid;
        arg_arr[1] = TRACE_PTR_LOW32(kap->func);
        arg_arr[2] = TRACE_PTR_LOW32(kap->arg);

        fill_mem(act, (void *) (arg_arr + 3), (void *) kap->attr, sizeof(struct _thread_attr));
        _TRACE_IN_W_0PTR(__KER_THREAD_CREATE, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_IN_F_0PTR(__KER_THREAD_CREATE, TRACE_PTR_LOW32(kap->func), TRACE_PTR_LOW32(kap->arg));
    }
}

int kdecl _trace_ker_thread_destroy(tThread * act, struct kerargs_thread_destroy *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_THREAD_DESTROY]) {
        uint32_t arg_arr[3];

        arg_arr[0] = (uint32_t) kap->tid;
        arg_arr[1] = (uint32_t) kap->priority;
        arg_arr[2] = TRACE_PTR_LOW32(kap->status);

        _TRACE_IN_W_0PTR(__KER_THREAD_DESTROY, arg_arr, 3);
    } else {
        _TRACE_IN_F_0PTR(__KER_THREAD_DESTROY, kap->tid, TRACE_PTR_LOW32(kap->status));
    }
}

int kdecl _trace_ker_thread_destroyall(tThread * act, struct kerargs_null *kap)
{
    _TRACE_IN_F_0PTR(__KER_THREAD_DESTROYALL, 0, 0);
}

int kdecl _trace_ker_thread_detach(tThread * act, struct kerargs_thread_detach *kap)
{
    _TRACE_IN_F_0PTR(__KER_THREAD_DETACH, kap->tid, 0);
}

int kdecl _trace_ker_thread_join(tThread * act, struct kerargs_thread_join *kap)
{
    _TRACE_IN_F_1PTR(__KER_THREAD_JOIN, kap->tid, TRACE_PTR_LOW32(kap->status), kap->status);
}

int kdecl _trace_ker_thread_cancel(tThread * act, struct kerargs_thread_cancel *kap)
{
    _TRACE_IN_F_0PTR(__KER_THREAD_CANCEL, kap->tid, TRACE_PTR_LOW32(kap->canstub));
}

int kdecl _trace_ker_thread_ctl(tThread * act, struct kerargs_thread_ctl *kap)
{
    _TRACE_IN_F_0PTR(__KER_THREAD_CTL, kap->cmd, TRACE_PTR_LOW32(kap->data));
}

int kdecl _trace_ker_interrupt_attach_thread(tThread *act, struct kerargs_interrupt_attach_thread *kap)
{
    _TRACE_IN_F_0PTR(__KER_INTERRUPT_ATTACH_THREAD, kap->intr, kap->flags);
}

int kdecl _trace_ker_interrupt_detach(tThread * act, struct kerargs_interrupt_detach *kap)
{
    _TRACE_IN_F_0PTR(__KER_INTERRUPT_DETACH, kap->id, 0);
}

int kdecl _trace_ker_interrupt_wait(tThread * act, struct kerargs_interrupt_wait *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_INTERRUPT_WAIT]) {
        uint32_t arg_arr[3];

        arg_arr[0] = kap->flags;
        if (kap->timeout) {
            arg_arr[1] = _TRACE_SEC(*kap->timeout);
            arg_arr[2] = _TRACE_NSEC(*kap->timeout);
        } else {
            arg_arr[1] = 0;
            arg_arr[2] = 0;
        }
        _TRACE_IN_W_0PTR(__KER_INTERRUPT_WAIT, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_IN_F_0PTR
            (__KER_INTERRUPT_WAIT, kap->flags, kap->timeout ? _TRACE_SEC(*kap->timeout) : 0);
    }
}

int kdecl _trace_ker_interrupt_mask(tThread * act, struct kerargs_interrupt_mask *kap)
{
    _TRACE_IN_F_0PTR(__KER_INTERRUPT_MASK, kap->intr, kap->id);
}

int kdecl _trace_ker_interrupt_unmask(tThread * act, struct kerargs_interrupt_unmask *kap)
{
    _TRACE_IN_F_0PTR(__KER_INTERRUPT_UNMASK, kap->intr, kap->id);
}

int kdecl _trace_ker_clock_time(tThread * act, struct kerargs_clock_time *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_CLOCK_TIME]) {
        uint32_t arg_arr[3];

        arg_arr[0] = (uint32_t) kap->id;
        if (kap->new) {
            arg_arr[1] = _TRACE_SEC(*kap->new);
            arg_arr[2] = _TRACE_NSEC(*kap->new);
        } else {
            arg_arr[1] = 0;
            arg_arr[2] = 0;
        }
        _TRACE_IN_W_1PTR(__KER_CLOCK_TIME, arg_arr, NUM_ELTS(arg_arr), kap->old);
    } else {
        _TRACE_IN_F_1PTR
            (__KER_CLOCK_TIME, kap->id, kap->new ? _TRACE_SEC(*kap->new) : 0, kap->old);
    }
}

int kdecl _trace_ker_clock_adjust(tThread * act, struct kerargs_clock_adjust *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_CLOCK_ADJUST]) {
        uint32_t arg_arr[1 + _TRACE_ROUND_UP(sizeof(struct _clockadjust))];

        arg_arr[0] = (uint32_t) kap->id;
        fill_mem(act, (void *) (arg_arr + 1), (void *) kap->new, sizeof(struct _clockadjust));
        _TRACE_IN_W_1PTR(__KER_CLOCK_ADJUST, arg_arr, NUM_ELTS(arg_arr), kap->old);
    } else {
        _TRACE_IN_F_1PTR
            (__KER_CLOCK_ADJUST, kap->id, _TRACE_DER_PTR(kap->new, tick_count), kap->old);
    }
}

int kdecl _trace_ker_clock_period(tThread * act, struct kerargs_clock_period *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_CLOCK_PERIOD]) {
        uint32_t arg_arr[1 + _TRACE_ROUND_UP(sizeof(struct _clockperiod))];

        arg_arr[0] = (uint32_t) kap->id;
        fill_mem(act, (void *) (arg_arr + 1), (void *) kap->new, sizeof(struct _clockperiod));
        _TRACE_IN_W_1PTR(__KER_CLOCK_PERIOD, arg_arr, NUM_ELTS(arg_arr), kap->old);
    } else {
        _TRACE_IN_F_1PTR(__KER_CLOCK_PERIOD, kap->id, _TRACE_DER_PTR(kap->new, nsec), kap->old);
    }
}

int kdecl _trace_ker_clock_id(tThread * act, struct kerargs_clock_id *kap)
{
    _TRACE_IN_F_0PTR(__KER_CLOCK_ID, kap->pid, kap->tid);
}

int kdecl _trace_ker_timer_create(tThread * act, struct kerargs_timer_create *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_TIMER_CREATE]) {
        uint32_t arg_arr[1 + _TRACE_ROUND_UP(sizeof(struct sigevent))];

        arg_arr[0] = (uint32_t) kap->id;
        fill_mem(act, (void *) (arg_arr + 1), (void *) kap->event, sizeof(struct sigevent));
        _TRACE_IN_W_0PTR(__KER_TIMER_CREATE, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_IN_F_0PTR
            (__KER_TIMER_CREATE,
             (uint32_t) kap->id, (uint32_t) _TRACE_DER_PTR(kap->event, sigev_notify)
            );
    }
}

int kdecl _trace_ker_timer_destroy(tThread * act, struct kerargs_timer_destroy *kap)
{
    _TRACE_IN_F_0PTR(__KER_TIMER_DESTROY, kap->id, 0);
}

int kdecl _trace_ker_timer_settime(tThread * act, struct kerargs_timer_settime *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_TIMER_SETTIME]) {
        uint32_t arg_arr[6];

        arg_arr[0] = (uint32_t) kap->id;
        arg_arr[1] = (uint32_t) kap->flags;
        fill_16B_itimer(act, kap->itime, arg_arr + 2);
        _TRACE_IN_W_1PTR(__KER_TIMER_SETTIME, arg_arr, NUM_ELTS(arg_arr), kap->oitime);
    } else {
        _TRACE_IN_F_1PTR
            (__KER_TIMER_SETTIME,
             kap->id, kap->itime ? _TRACE_SEC(kap->itime->nsec) : 0, kap->oitime);
    }
}

int kdecl _trace_ker_timer_info(tThread * act, struct kerargs_timer_info *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_TIMER_INFO]) {
        uint32_t arg_arr[4];

        arg_arr[0] = (uint32_t) kap->pid;
        arg_arr[1] = (uint32_t) kap->id;
        arg_arr[2] = (uint32_t) kap->flags;
        arg_arr[3] = TRACE_PTR_LOW32(kap->info);

        _TRACE_IN_W_1PTR(__KER_TIMER_INFO, arg_arr, 4, kap->info);
    } else {
        _TRACE_IN_F_1PTR(__KER_TIMER_INFO, kap->pid, kap->id, kap->info);
    }
}

int kdecl _trace_ker_timer_alarm(tThread * act, struct kerargs_timer_alarm *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_TIMER_ALARM]) {
        uint32_t arg_arr[5];

        arg_arr[0] = (uint32_t) kap->id;
        fill_16B_itimer(act, kap->itime, arg_arr + 1);
        _TRACE_IN_W_1PTR(__KER_TIMER_ALARM, arg_arr, NUM_ELTS(arg_arr), kap->otime);
    } else {
        _TRACE_IN_F_1PTR
            (__KER_TIMER_ALARM,
             kap->id, kap->itime ? _TRACE_SEC(kap->itime->nsec) : 0, kap->otime);
    }
}

int kdecl _trace_ker_timer_timeout(tThread * act, struct kerargs_timer_timeout *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_TIMER_TIMEOUT]) {
        uint32_t arg_arr[4 + _TRACE_ROUND_UP(sizeof(struct sigevent))];

        arg_arr[0] = (uint32_t) kap->id;
        arg_arr[1] = kap->timeout_flags;
        if (kap->ntime) {
            arg_arr[2] = _TRACE_SEC(*kap->ntime);
            arg_arr[3] = _TRACE_NSEC(*kap->ntime);
        } else {
            arg_arr[2] = 0;
            arg_arr[3] = 0;
        }
        fill_mem(act, (void *) (arg_arr + 4), (void *) kap->event, sizeof(struct sigevent));
        _TRACE_IN_W_1PTR(__KER_TIMER_TIMEOUT, arg_arr, NUM_ELTS(arg_arr), kap->otime);
    } else {
        _TRACE_IN_F_1PTR
            (__KER_TIMER_TIMEOUT,
             kap->timeout_flags, kap->ntime ? _TRACE_SEC(*kap->ntime) : 0, kap->otime);
    }
}

int kdecl _trace_ker_sync_create(tThread * act, struct kerargs_sync_create *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_SYNC_CREATE]) {
        uint32_t arg_arr[8];

        arg_arr[0] = kap->type;
        arg_arr[1] = TRACE_PTR_LOW32(kap->sync);
        fill_8B_sync_t(act, kap->sync, arg_arr + 2);
        fill_mem(act, (void *) (arg_arr + 4), (void *) kap->attr, (size_t) 16);
        _TRACE_IN_W_0PTR(__KER_SYNC_CREATE, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_IN_F_0PTR(__KER_SYNC_CREATE, kap->type, TRACE_PTR_LOW32(kap->sync));
    }
}

int kdecl _trace_ker_sync_destroy(tThread * act, struct kerargs_sync_destroy *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_SYNC_DESTROY]) {
        uint32_t arg_arr[3];

        arg_arr[0] = TRACE_PTR_LOW32(kap->sync);
        fill_8B_sync_t(act, kap->sync, arg_arr + 1);
        _TRACE_IN_W_0PTR(__KER_SYNC_DESTROY, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_IN_F_0PTR
            (__KER_SYNC_DESTROY, TRACE_PTR_LOW32(kap->sync), _TRACE_DER_PTR(kap->sync, owner)
            );
    }
}

int kdecl _trace_ker_sync_mutex_lock(tThread * act, struct kerargs_sync_mutex_lock *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_SYNC_MUTEX_LOCK]) {
        uint32_t arg_arr[3];

        arg_arr[0] = TRACE_PTR_LOW32(kap->sync);
        fill_8B_sync_t(act, kap->sync, arg_arr + 1);
        _TRACE_IN_W_0PTR(__KER_SYNC_MUTEX_LOCK, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_IN_F_0PTR
            (__KER_SYNC_MUTEX_LOCK, TRACE_PTR_LOW32(kap->sync), _TRACE_DER_PTR(kap->sync, owner)
            );
    }
}

int kdecl _trace_ker_sync_mutex_unlock(tThread * act, struct kerargs_sync_mutex_unlock *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_SYNC_MUTEX_UNLOCK]) {
        uint32_t arg_arr[3];

        arg_arr[0] = TRACE_PTR_LOW32(kap->sync);
        fill_8B_sync_t(act, kap->sync, arg_arr + 1);
        _TRACE_IN_W_0PTR(__KER_SYNC_MUTEX_UNLOCK, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_IN_F_0PTR
            (__KER_SYNC_MUTEX_UNLOCK, TRACE_PTR_LOW32(kap->sync), _TRACE_DER_PTR(kap->sync, owner)
            );
    }
}

int kdecl _trace_ker_sync_condvar_wait(tThread * act, struct kerargs_sync_condvar_wait *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_SYNC_CONDVAR_WAIT]) {
        uint32_t arg_arr[6];

        arg_arr[0] = TRACE_PTR_LOW32(kap->sync);
        arg_arr[1] = TRACE_PTR_LOW32(kap->mutex);
        fill_8B_sync_t(act, kap->sync, arg_arr + 2);
        fill_8B_sync_t(act, kap->mutex, arg_arr + 4);
        _TRACE_IN_W_0PTR(__KER_SYNC_CONDVAR_WAIT, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_IN_F_0PTR(__KER_SYNC_CONDVAR_WAIT, TRACE_PTR_LOW32(kap->sync), TRACE_PTR_LOW32(kap->mutex));
    }
}

int kdecl _trace_ker_sync_condvar_signal(tThread * act, struct kerargs_sync_condvar_signal *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_SYNC_CONDVAR_SIGNAL]) {
        uint32_t arg_arr[4];

        arg_arr[0] = TRACE_PTR_LOW32(kap->sync);
        arg_arr[1] = (uint32_t) kap->all;
        fill_8B_sync_t(act, kap->sync, arg_arr + 2);
        _TRACE_IN_W_0PTR(__KER_SYNC_CONDVAR_SIGNAL, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_IN_F_0PTR(__KER_SYNC_CONDVAR_SIGNAL, TRACE_PTR_LOW32(kap->sync), kap->all);
    }
}

int kdecl _trace_ker_sync_sem_post(tThread * act, struct kerargs_sync_sem_post *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_SYNC_SEM_POST]) {
        uint32_t arg_arr[3];

        arg_arr[0] = TRACE_PTR_LOW32(kap->sync);
        fill_8B_sync_t(act, kap->sync, arg_arr + 1);
        _TRACE_IN_W_0PTR(__KER_SYNC_SEM_POST, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_IN_F_0PTR
            (__KER_SYNC_SEM_POST, TRACE_PTR_LOW32(kap->sync), _TRACE_DER_PTR(kap->sync, count)
            );
    }
}

int kdecl _trace_ker_sync_sem_wait(tThread * act, struct kerargs_sync_sem_wait *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_SYNC_SEM_WAIT]) {
        uint32_t arg_arr[4];

        arg_arr[0] = TRACE_PTR_LOW32(kap->sync);
        arg_arr[1] = (uint32_t) kap->try;
        fill_8B_sync_t(act, kap->sync, arg_arr + 2);
        _TRACE_IN_W_0PTR(__KER_SYNC_SEM_WAIT, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_IN_F_0PTR
            (__KER_SYNC_SEM_WAIT, TRACE_PTR_LOW32(kap->sync), _TRACE_DER_PTR(kap->sync, count)
            );
    }
}

int kdecl _trace_ker_sync_ctl(tThread * act, struct kerargs_sync_ctl *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_SYNC_CTL]) {
        uint32_t arg_arr[5];

        arg_arr[0] = (uint32_t) kap->cmd;
        arg_arr[1] = TRACE_PTR_LOW32(kap->sync);
        arg_arr[2] = TRACE_PTR_LOW32(kap->data);
        fill_8B_sync_t(act, kap->sync, arg_arr + 3);
        _TRACE_IN_W_0PTR(__KER_SYNC_CTL, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_IN_F_0PTR(__KER_SYNC_CTL, kap->cmd, TRACE_PTR_LOW32(kap->sync));
    }
}

int kdecl _trace_ker_sync_mutex_revive(tThread * act, struct kerargs_sync_mutex_revive *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_SYNC_MUTEX_REVIVE]) {
        uint32_t arg_arr[3];

        arg_arr[0] = TRACE_PTR_LOW32(kap->sync);
        fill_8B_sync_t(act, kap->sync, arg_arr + 1);
        _TRACE_IN_W_0PTR(__KER_SYNC_MUTEX_REVIVE, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_IN_F_0PTR
            (__KER_SYNC_MUTEX_REVIVE, TRACE_PTR_LOW32(kap->sync), _TRACE_DER_PTR(kap->sync, owner)
            );
    }
}

int kdecl _trace_ker_sched_get(tThread * act, struct kerargs_sched_get *kap)
{
    _TRACE_IN_F_1PTR(__KER_SCHED_GET, kap->pid, kap->tid, kap->param);
}

int kdecl _trace_ker_sched_set(tThread * act, struct kerargs_sched_set *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_SCHED_SET]) {
        uint32_t arg_arr[3 + _TRACE_ROUND_UP(sizeof(struct sched_param))];

        arg_arr[0] = (uint32_t) kap->pid;
        arg_arr[1] = (uint32_t) kap->tid;
        arg_arr[2] = (uint32_t) kap->policy;

        fill_mem(act, (void *) (arg_arr + 3), (void *) kap->param, sizeof(struct sched_param));
        _TRACE_IN_W_0PTR(__KER_SCHED_SET, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_IN_F_0PTR(__KER_SCHED_SET, kap->pid, _TRACE_DER_PTR(kap->param, sched_priority)
            );
    }
}

int kdecl _trace_ker_sched_yield(tThread * act, struct kerargs_null *kap)
{
    _TRACE_IN_F_0PTR(__KER_SCHED_YIELD, 0, 0);
}

int kdecl _trace_ker_sched_info(tThread * act, struct kerargs_sched_info *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_SCHED_INFO]) {
        _TRACE_IN_F_1PTR(__KER_SCHED_INFO, kap->pid, kap->policy, kap->info);
    } else {
        _TRACE_IN_F_0PTR(__KER_SCHED_INFO, kap->pid, kap->policy);
    }
}

int kdecl _trace_ker_net_cred(tThread * act, struct kerargs_net_cred *kap)
{
    _TRACE_IN_F_1PTR(__KER_NET_CRED, kap->coid, TRACE_PTR_LOW32(kap->info), kap->info);
}

int kdecl _trace_ker_net_vtid(tThread * act, struct kerargs_net_vtid *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_NET_VTID]) {
        uint32_t arg_arr[2 + _TRACE_ROUND_UP(sizeof(struct _vtid_info))];

        arg_arr[0] = (uint32_t) kap->vtid;
        arg_arr[1] = TRACE_PTR_LOW32(kap->info);
        fill_mem(act, (void *) (arg_arr + 2), (void *) kap->info, sizeof(struct _vtid_info));
        _TRACE_IN_W_0PTR(__KER_NET_VTID, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_IN_F_0PTR(__KER_NET_VTID, (uint32_t) kap->vtid, TRACE_PTR_LOW32(kap->info));
    }
}

int kdecl _trace_ker_net_unblock(tThread * act, struct kerargs_net_unblock *kap)
{
    _TRACE_IN_F_0PTR(__KER_NET_UNBLOCK, kap->vtid, 0);
}

int kdecl _trace_ker_net_infoscoid(tThread * act, struct kerargs_net_infoscoid *kap)
{
    _TRACE_IN_F_0PTR(__KER_NET_INFOSCOID, kap->scoid, kap->infoscoid);
}

/* _trace_ker_net_signal_kill removed — signals eliminated */


// Intercepting return values/"input arguments"
static void _trace_ex_ker_empty(tThread * act, struct kerargs_null *kap)
{
    _TRACE_OUT_F(_TRACE_GETSYSCALL(act->syscall), 0);
}

static void _trace_ex_ker_trace_event(tThread * act, struct kerargs_trace_event *kap)
{
    _TRACE_OUT_F(__KER_TRACE_EVENT, 0);
}

static void _trace_ex_ker_ring0(tThread * act, struct kerargs_ring0 *kap)
{
    _TRACE_OUT_F(__KER_RING0, 0);
}

static void _trace_ex_ker_sys_cpupage_get(tThread * act, struct kerargs_sys_cpupage_get *kap)
{
    _TRACE_OUT_F(__KER_SYS_CPUPAGE_GET, 0);
}

static void _trace_ex_ker_sys_cpupage_set(tThread * act, struct kerargs_sys_cpupage_set *kap)
{
    _TRACE_OUT_F(__KER_SYS_CPUPAGE_SET, 0);
}

static void _trace_ex_ker_msg_current(tThread * act, struct kerargs_msg_current *kap)
{
    _TRACE_OUT_F(__KER_MSG_CURRENT, 0);
}

static void _trace_ex_ker_msg_sendv(tThread * act, struct kerargs_msg_sendv *kap)
{
    int n = _TRACE_GETSYSCALL(act->syscall);

    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[n]) {
        uint32_t arg_arr[4];

        if (act->process != net.prp) {
            if (_TRACE_TESTARGERR(act)) {
                fill_12B_IOV(act, kap->rmsg, kap->rparts, (arg_arr + 1));
            }
            _TRACE_OUT_W(n, arg_arr, 4);
        } else {
            _TRACE_OUT_F(n, kap->rparts);
        }
    } else {
        if (act->process != net.prp) {
            _TRACE_OUT_F(n, read_4B_IOV(act, kap->rmsg, kap->rparts));
        } else {
            _TRACE_OUT_F(n, kap->rparts);
        }
    }
}

static void _trace_ex_ker_msg_error(tThread * act, struct kerargs_msg_error *kap)
{
    _TRACE_OUT_F(__KER_MSG_ERROR, 0);
}

static void _trace_ex_ker_msg_receivev(tThread * act, struct kerargs_msg_receivev *kap)
{
    int n = _TRACE_GETSYSCALL(act->syscall);

    if ((trace_masks.comm_mask[QRV_TRACE_COMM_RMSG] & _TRACE_ENTER_COMM ||
         trace_masks.comm_mask[QRV_TRACE_COMM_RPULSE] & _TRACE_ENTER_COMM) &&
        act->syscall & _TRACE_COMM_IPC_EXIT) {
        comm_em(act, NULL, 0U, QRV_TRACE_COMM_RMSG);
        SET_XFER_HANDLER(&xfer_trace_str_fault_handler);
    }

    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[n]) {
        uint32_t arg_arr[17];

        if (_TRACE_TESTARGERR(act)) {
            fill_12B_IOV(act, kap->rmsg, kap->rparts, (arg_arr + 1));
            fill_52B_msg_info(act, kap->info, (arg_arr + 4));
        }
        _TRACE_OUT_W(n, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_OUT_F(n, read_4B_IOV(act, kap->rmsg, kap->rparts));
    }
    SET_XFER_HANDLER(NULL);
}

static void _trace_ex_ker_msg_replyv(tThread * act, struct kerargs_msg_replyv *kap)
{
    _TRACE_OUT_F(__KER_MSG_REPLYV, 0);
}

static void _trace_ex_ker_msg_readv(tThread * act, struct kerargs_msg_readv *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_MSG_READV]) {
        uint32_t arg_arr[4];

        if (_TRACE_TESTARGERR(act)) {
            fill_12B_IOV(act, kap->rmsg, kap->rparts, (arg_arr + 1));
        }
        _TRACE_OUT_W(__KER_MSG_READV, arg_arr, 4);
    } else {
        _TRACE_OUT_F(__KER_MSG_READV, read_4B_IOV(act, kap->rmsg, kap->rparts));
    }
}

static void _trace_ex_ker_msg_writev(tThread * act, struct kerargs_msg_writev *kap)
{
    _TRACE_OUT_F(__KER_MSG_WRITEV, 0);
}

static void _trace_ex_ker_msg_readwritev(tThread * act, struct kerargs_msg_readwritev *kap)
{
    _TRACE_OUT_F(__KER_MSG_READWRITEV, 0);
}

static void _trace_ex_ker_msg_info(tThread * act, struct kerargs_msg_info *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_MSG_INFO]) {
        uint32_t arg_arr[14];

        if (_TRACE_TESTARGERR(act)) {
            fill_52B_msg_info(act, kap->info, (arg_arr + 1));
        }
        _TRACE_OUT_W(__KER_MSG_INFO, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_OUT_F(__KER_MSG_INFO, _TRACE_DER_PTR(kap->info, nd));
    }
}

static void _trace_ex_ker_msg_sendpulse(tThread * act, struct kerargs_msg_sendpulse *kap)
{
    _TRACE_OUT_F(__KER_MSG_SEND_PULSE, 0);
}

static void _trace_ex_ker_msg_deliver_event(tThread * act, struct kerargs_msg_deliver_event *kap)
{
    _TRACE_OUT_F(__KER_MSG_DELIVER_EVENT, TRACE_PTR_LOW32(kap->event));
}

static void _trace_ex_ker_msg_keydata(tThread * act, struct kerargs_msg_keydata *kap)
{
    _TRACE_OUT_F(__KER_MSG_KEYDATA, kap->newkey ? *kap->newkey : 0);
}

static void _trace_ex_ker_msg_readiov(tThread * act, struct kerargs_msg_readiov *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_MSG_READIOV]) {
        uint32_t arg_arr[4];

        if (_TRACE_TESTARGERR(act)) {
            fill_12B_IOV(act, kap->iov, kap->parts, (arg_arr + 1));
        }
        _TRACE_OUT_W(__KER_MSG_READIOV, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_OUT_F(__KER_MSG_READIOV, read_4B_IOV(act, kap->iov, kap->parts));
    }
}

static void _trace_ex_ker_msg_verify_event(tThread * act, struct kerargs_msg_verify_event *kap)
{
    _TRACE_OUT_F(__KER_MSG_VERIFY_EVENT, 0);
}

/* _trace_ex_ker_signal_* removed — signals eliminated from QRV */

static void _trace_ex_ker_channel_create(tThread * act, struct kerargs_channel_create *kap)
{
    _TRACE_OUT_F(__KER_CHANNEL_CREATE, 0);
}

static void _trace_ex_ker_channel_destroy(tThread * act, struct kerargs_channel_destroy *kap)
{
    _TRACE_OUT_F(__KER_CHANNEL_DESTROY, 0);
}

static void _trace_ex_ker_channel_connect_attrs(tThread * act,
                                                struct kerargs_channel_connect_attr *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_CHANCON_ATTR]) {
        uint32_t arg_arr[2 + _TRACE_ROUND_UP(sizeof(union _channel_connect_attr))];

        arg_arr[0] = (uint32_t) kap->id;
        arg_arr[1] = (uint32_t) kap->flags;

        if (kap->old_attrs && _TRACE_TESTARGERR(act)) {
            fill_mem(act, (void *) (arg_arr + 2), (void *) kap->old_attrs,
                     sizeof(union _channel_connect_attr));
        } else {
            memset((void *) (arg_arr + 2), 0, sizeof(union _channel_connect_attr));
        }
        _TRACE_OUT_W(__KER_CHANCON_ATTR, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_OUT_F(__KER_CHANCON_ATTR, 0);
    }
}

static void _trace_ex_ker_connect_attach(tThread * act, struct kerargs_connect_attach *kap)
{
    _TRACE_OUT_F(__KER_CONNECT_ATTACH, 0);
}

static void _trace_ex_ker_connect_detach(tThread * act, struct kerargs_connect_detach *kap)
{
    _TRACE_OUT_F(__KER_CONNECT_DETACH, 0);
}

static void _trace_ex_ker_connect_server_info(tThread * act, struct kerargs_connect_server_info *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_CONNECT_SERVER_INFO]) {
        uint32_t arg_arr[14];

        if (_TRACE_TESTARGERR(act)) {
            fill_52B_msg_info(act, kap->info, (arg_arr + 1));
        }
        _TRACE_OUT_W(__KER_CONNECT_SERVER_INFO, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_OUT_F(__KER_CONNECT_SERVER_INFO, _TRACE_DER_PTR(kap->info, nd));
    }
}

static void _trace_ex_ker_connect_client_info(tThread * act, struct kerargs_connect_client_info *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_CONNECT_CLIENT_INFO]) {
        uint32_t arg_arr[1 + _TRACE_ROUND_UP(sizeof(struct _client_info))];

        if (_TRACE_TESTARGERR(act)) {
            fill_mem(act, (void *) (arg_arr + 1), (void *) kap->info, sizeof(struct _client_info));
        }
        _TRACE_OUT_W(__KER_CONNECT_CLIENT_INFO, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_OUT_F(__KER_CONNECT_CLIENT_INFO, _TRACE_DER_PTR(kap->info, nd));
    }
}

static void _trace_ex_ker_connect_flags(tThread * act, struct kerargs_connect_flags *kap)
{
    _TRACE_OUT_F(__KER_CONNECT_FLAGS, 0);
}

static void _trace_ex_ker_thread_create(tThread * act, struct kerargs_thread_create *kap)
{
    _TRACE_OUT_F(__KER_THREAD_CREATE, SYNC_OWNER(act));
}

static void _trace_ex_ker_thread_destroy(tThread * act, struct kerargs_thread_destroy *kap)
{
    _TRACE_OUT_F(__KER_THREAD_DESTROY, 0);
}

static void _trace_ex_ker_thread_destroyall(tThread * act, struct kerargs_null *kap)
{
    _TRACE_OUT_F(__KER_THREAD_DESTROYALL, 0);
}

static void _trace_ex_ker_thread_detach(tThread * act, struct kerargs_thread_detach *kap)
{
    _TRACE_OUT_F(__KER_THREAD_DETACH, 0);
}

static void _trace_ex_ker_thread_join(tThread * act, struct kerargs_thread_join *kap)
{
    _TRACE_OUT_F(__KER_THREAD_JOIN, kap->status ? *(uint32_t *) kap->status : 0);
}

static void _trace_ex_ker_thread_cancel(tThread * act, struct kerargs_thread_cancel *kap)
{
    _TRACE_OUT_F(__KER_THREAD_CANCEL, 0);
}

static void _trace_ex_ker_thread_ctl(tThread * act, struct kerargs_thread_ctl *kap)
{
    _TRACE_OUT_F(__KER_THREAD_CTL, 0);
}

static void _trace_ex_ker_interrupt_attach_thread(tThread *act,
                                                  struct kerargs_interrupt_attach_thread *kap)
{
    _TRACE_OUT_F(__KER_INTERRUPT_ATTACH_THREAD, 0);
}

static void _trace_ex_ker_interrupt_detach(tThread * act, struct kerargs_interrupt_detach *kap)
{
    _TRACE_OUT_F(__KER_INTERRUPT_DETACH, 0);
}

static void _trace_ex_ker_interrupt_wait(tThread * act, struct kerargs_interrupt_wait *kap)
{
    _TRACE_OUT_F(__KER_INTERRUPT_WAIT, TRACE_PTR_LOW32(kap->timeout));
}

static void _trace_ex_ker_interrupt_mask(tThread * act, struct kerargs_interrupt_mask *kap)
{
    _TRACE_OUT_F(__KER_INTERRUPT_MASK, 0);
}

static void _trace_ex_ker_interrupt_unmask(tThread * act, struct kerargs_interrupt_unmask *kap)
{
    _TRACE_OUT_F(__KER_INTERRUPT_UNMASK, 0);
}

static void _trace_ex_ker_clock_time(tThread * act, struct kerargs_clock_time *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_CLOCK_TIME]) {
        uint32_t arg_arr[3];

        if (kap->old && _TRACE_TESTARGERR(act)) {
            arg_arr[1] = _TRACE_SEC(*kap->old);
            arg_arr[2] = _TRACE_NSEC(*kap->old);
        } else {
            arg_arr[1] = 0;
            arg_arr[2] = 0;
        }
        _TRACE_OUT_W(__KER_CLOCK_TIME, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_OUT_F(__KER_CLOCK_TIME, kap->old ? _TRACE_SEC(*kap->old) : 0);
    }
}

static void _trace_ex_ker_clock_adjust(tThread * act, struct kerargs_clock_adjust *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_CLOCK_ADJUST]) {
        uint32_t arg_arr[1 + _TRACE_ROUND_UP(sizeof(struct _clockadjust))];

        if (_TRACE_TESTARGERR(act)) {
            fill_mem(act, (void *) (arg_arr + 1), (void *) kap->old, sizeof(struct _clockadjust));
        }
        _TRACE_OUT_W(__KER_CLOCK_ADJUST, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_OUT_F(__KER_CLOCK_ADJUST, _TRACE_DER_PTR(kap->old, tick_count));
    }
}

static void _trace_ex_ker_clock_period(tThread * act, struct kerargs_clock_period *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_CLOCK_PERIOD]) {
        uint32_t arg_arr[1 + _TRACE_ROUND_UP(sizeof(struct _clockperiod))];

        if (_TRACE_TESTARGERR(act)) {
            fill_mem(act, (void *) (arg_arr + 1), (void *) kap->old, sizeof(struct _clockperiod));
        }
        _TRACE_OUT_W(__KER_CLOCK_PERIOD, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_OUT_F(__KER_CLOCK_PERIOD, _TRACE_DER_PTR(kap->old, nsec));
    }
}

static void _trace_ex_ker_clock_id(tThread * act, struct kerargs_clock_id *kap)
{
    _TRACE_OUT_F(__KER_CLOCK_ID, 0);
}

static void _trace_ex_ker_timer_create(tThread * act, struct kerargs_timer_create *kap)
{
    _TRACE_OUT_F(__KER_TIMER_CREATE, 0);
}

static void _trace_ex_ker_timer_destroy(tThread * act, struct kerargs_timer_destroy *kap)
{
    _TRACE_OUT_F(__KER_TIMER_DESTROY, 0);
}

static void _trace_ex_ker_timer_settime(tThread * act, struct kerargs_timer_settime *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_TIMER_SETTIME]) {
        uint32_t arg_arr[6];

        if (_TRACE_TESTARGERR(act)) {
            fill_16B_itimer(act, kap->oitime, arg_arr + 1);
        }
        _TRACE_OUT_W(__KER_TIMER_SETTIME, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_OUT_F(__KER_TIMER_SETTIME, kap->oitime ? _TRACE_SEC(kap->oitime->nsec) : 0);
    }
}

static void _trace_ex_ker_timer_info(tThread * act, struct kerargs_timer_info *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_TIMER_INFO]) {
        uint32_t arg_arr[1 + _TRACE_ROUND_UP(sizeof(struct _timer_info))];

        if (kap->info && _TRACE_TESTARGERR(act)) {
            fill_16B_itimer(act, &kap->info->itime, arg_arr + 1);
            fill_16B_itimer(act, &kap->info->otime, arg_arr + 5);
            (void) memcpy
                ((void *) (arg_arr + 9),
                 (void *) ((size_t) kap->info + (sizeof(uint32_t) * 8)),
                 sizeof(struct _timer_info) - (sizeof(uint32_t) * 8)
                );
        } else {
            (void) memset((void *) (arg_arr + 1), 0, sizeof(struct _timer_info)
                );
        }
        _TRACE_OUT_W(__KER_TIMER_INFO, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_OUT_F(__KER_TIMER_INFO, kap->info ? _TRACE_SEC(kap->info->itime.nsec) : 0);
    }
}

static void _trace_ex_ker_timer_alarm(tThread * act, struct kerargs_timer_alarm *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_TIMER_ALARM]) {
        uint32_t arg_arr[5];

        if (_TRACE_TESTARGERR(act)) {
            fill_16B_itimer(act, kap->otime, arg_arr + 1);
        }
        _TRACE_OUT_W(__KER_TIMER_ALARM, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_OUT_F(__KER_TIMER_ALARM, kap->otime ? _TRACE_SEC(kap->otime->nsec) : 0);
    }
}

static void _trace_ex_ker_timer_timeout(tThread * act, struct kerargs_timer_timeout *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_TIMER_TIMEOUT]) {
        uint32_t arg_arr[4 + _TRACE_ROUND_UP(sizeof(struct sigevent))];

        if (kap->otime && _TRACE_TESTARGERR(act)) {
            arg_arr[1] = _TRACE_SEC(*kap->otime);
            arg_arr[2] = _TRACE_NSEC(*kap->otime);
        } else {
            arg_arr[1] = 0;
            arg_arr[2] = 0;
        }
        _TRACE_OUT_W(__KER_TIMER_TIMEOUT, arg_arr, 3);
    } else {
        _TRACE_OUT_F(__KER_TIMER_TIMEOUT, kap->otime ? _TRACE_SEC(*kap->otime) : 0);
    }
}

static void _trace_ex_ker_sync_create(tThread * act, struct kerargs_sync_create *kap)
{
    _TRACE_OUT_F(__KER_SYNC_CREATE, 0);
}

static void _trace_ex_ker_sync_destroy(tThread * act, struct kerargs_sync_destroy *kap)
{
    _TRACE_OUT_F(__KER_SYNC_DESTROY, 0);
}

static void _trace_ex_ker_sync_mutex_lock(tThread * act, struct kerargs_sync_mutex_lock *kap)
{
    _TRACE_OUT_F(__KER_SYNC_MUTEX_LOCK, 0);
}

static void _trace_ex_ker_sync_mutex_unlock(tThread * act, struct kerargs_sync_mutex_unlock *kap)
{
    _TRACE_OUT_F(__KER_SYNC_MUTEX_UNLOCK, 0);
}

static void _trace_ex_ker_sync_condvar_wait(tThread * act, struct kerargs_sync_condvar_wait *kap)
{
    _TRACE_OUT_F(__KER_SYNC_CONDVAR_WAIT, 0);
}

static void _trace_ex_ker_sync_condvar_signal(tThread * act, struct kerargs_sync_condvar_signal *kap)
{
    _TRACE_OUT_F(__KER_SYNC_CONDVAR_SIGNAL, 0);
}

static void _trace_ex_ker_sync_sem_post(tThread * act, struct kerargs_sync_sem_post *kap)
{
    _TRACE_OUT_F(__KER_SYNC_SEM_POST, 0);
}

static void _trace_ex_ker_sync_sem_wait(tThread * act, struct kerargs_sync_sem_wait *kap)
{
    _TRACE_OUT_F(__KER_SYNC_SEM_WAIT, 0);
}

static void _trace_ex_ker_sync_ctl(tThread * act, struct kerargs_sync_ctl *kap)
{
    _TRACE_OUT_F(__KER_SYNC_CTL, 0);
}

static void _trace_ex_ker_sync_mutex_revive(tThread * act, struct kerargs_sync_mutex_revive *kap)
{
    _TRACE_OUT_F(__KER_SYNC_MUTEX_REVIVE, 0);
}

static void _trace_ex_ker_sched_get(tThread * act, struct kerargs_sched_get *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_SCHED_GET]) {
        uint32_t arg_arr[1 + _TRACE_ROUND_UP(sizeof(struct sched_param))];

        if (_TRACE_TESTARGERR(act)) {
            fill_mem(act, (void *) (arg_arr + 1), kap->param, sizeof(struct sched_param));
        }
        _TRACE_OUT_W(__KER_SCHED_GET, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_OUT_F(__KER_SCHED_GET, _TRACE_DER_PTR(kap->param, sched_priority));
    }
}

static void _trace_ex_ker_sched_set(tThread * act, struct kerargs_sched_set *kap)
{
    _TRACE_OUT_F(__KER_SCHED_SET, 0);
}

static void _trace_ex_ker_sched_yield(tThread * act, struct kerargs_null *kap)
{
    _TRACE_OUT_F(__KER_SCHED_YIELD, 0);
}

static void _trace_ex_ker_sched_info(tThread * act, struct kerargs_sched_info *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_SCHED_INFO]) {
        uint32_t arg_arr[6];

        if (kap->info && _TRACE_TESTARGERR(act)) {
            arg_arr[1] = (uint32_t) kap->info->priority_min;
            arg_arr[2] = (uint32_t) kap->info->priority_max;
            arg_arr[3] = _TRACE_SEC(kap->info->interval);
            arg_arr[4] = _TRACE_NSEC(kap->info->interval);
            arg_arr[5] = (uint32_t) kap->info->priority_priv;
        } else {
            (void) memset((void *) arg_arr, 0, sizeof(arg_arr));
        }
        _TRACE_OUT_W(__KER_SCHED_INFO, arg_arr, NUM_ELTS(arg_arr));
    } else {
        if (kap->info && _TRACE_TESTARGERR(act)) {
            _TRACE_OUT_F(__KER_SCHED_INFO, (uint32_t) kap->info->priority_max);
        } else {
            _TRACE_OUT_F(__KER_SCHED_INFO, (uint32_t) 0);
        }
    }
}

static void _trace_ex_ker_net_cred(tThread * act, struct kerargs_net_cred *kap)
{
    if (_TRACE_CALL_ARG_WIDE & trace_masks.ker_call_masks[__KER_NET_CRED]) {
        uint32_t arg_arr[1 + _TRACE_ROUND_UP(sizeof(struct _client_info))];

        if (_TRACE_TESTARGERR(act)) {
            fill_mem(act, (void *) (arg_arr + 1), kap->info, sizeof(struct _client_info));
        }
        _TRACE_OUT_W(__KER_NET_CRED, arg_arr, NUM_ELTS(arg_arr));
    } else {
        _TRACE_OUT_F(__KER_NET_CRED, _TRACE_DER_PTR(kap->info, nd));
    }
}

static void _trace_ex_ker_net_vtid(tThread * act, struct kerargs_net_vtid *kap)
{
    _TRACE_OUT_F(__KER_NET_VTID, 0);
}

static void _trace_ex_ker_net_unblock(tThread * act, struct kerargs_net_unblock *kap)
{
    _TRACE_OUT_F(__KER_NET_UNBLOCK, 0);
}

static void _trace_ex_ker_net_infoscoid(tThread * act, struct kerargs_net_infoscoid *kap)
{
    _TRACE_OUT_F(__KER_NET_INFOSCOID, 0);
}

/* _trace_ex_ker_net_signal_kill removed — signals eliminated.
 * The kernel-call table routes the net_signal_kill slot to _bad. */

#define _trace_ex_ker_nop	_trace_ex_ker_empty
#define _trace_ex_ker_bad	_trace_ex_ker_empty
#define _trace_ex_ker_dbgprint	_trace_ex_ker_empty

void (*const _trace_ex_ker_table[])() = {
    MK_KERTABLE(_trace_ex_ker)
};

void _trace_ker_exit(tThread * act)
{
    uint32_t n = _TRACE_GETSYSCALL(act->syscall);

    if (_TRACE_GETSTATE(act->syscall) > 1) {
        if (_TRACE_CHK_ENTRY(act, _TRACE_EXIT_CALL, n)) {
            if (_TRACE_GETARGSFLAG(act)) {
                specret_kernel();
                unlock_kernel();
                SET_XFER_HANDLER(&xfer_trace_str_fault_handler);
                (*_trace_ex_ker_table[n]) (act, (void *) _TRACE_ARGPTR(act));
                SET_XFER_HANDLER(NULL);
                lock_kernel();
                unspecret_kernel();
            } else {
                (void) add_trace_event
                    (_TRACE_MAKE_CODE
                     (get_cpunum(), _TRACE_STRUCT_S, _TRACE_KER_CALL_C,
                      (2 * _TRACE_MAX_KER_CALL_NUM) + n), 0, 0, 0);
            }
        }
        _TRACE_EXITCALL(act->syscall);
        act->syscall |= _TRACE_COMM_CALL_EXIT;
    } else if (n == __KER_MSG_RECEIVEV || n == __KER_MSG_RECEIVEPULSEV) {
        if ((trace_masks.comm_mask[QRV_TRACE_COMM_RMSG] & _TRACE_ENTER_COMM ||
             trace_masks.comm_mask[QRV_TRACE_COMM_RPULSE] & _TRACE_ENTER_COMM) &&
            !(act->syscall & _TRACE_COMM_CALL_EXIT) && act->syscall & _TRACE_COMM_IPC_EXIT) {
            comm_em(act, NULL, 0U, (uint32_t) ~QRV_TRACE_COMM_RMSG);
        }
    }
    if (trace_force_flush) {
        (void) trace_flushbuffer();
    }

    return;
}

#define _trace_ker_nop	_trace_ker_empty
#define _trace_ker_bad	_trace_ker_empty
#define _trace_ker_dbgprint	ker_dbgprint

int kdecl(*_trace_ker_call_table[]) () = {
    MK_KERTABLE(_trace_ker)
};


int kdecl(*_trace_call_table[]) () = {
    MK_KERTABLE(ker)
};

const int ker_call_entry_num = NUM_ELTS(_trace_call_table);

#endif
