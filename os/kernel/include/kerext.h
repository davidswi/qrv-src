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

//
// Covers for ker_ring0 calls
//

//
// Kernel calls which are installed by the process manager
//
int CredGet(pid_t pid, struct _cred_info *cip);
int CredSet(pid_t pid, struct _cred_info *cip);
int CredDirty(pid_t pid);
void DebugInstall(int code);
int DebugAttach(pid_t pid, unsigned flags);
int DebugDetach(pid_t pid);
int DebugProcess(enum qrv_debug_request request, pid_t pid, int tid, union qrv_debug_data *data);
int DebugChannel(tChannel * chp, debug_channel_t * data);
int PageFaultWait(struct fault_info *);
int PageWait(uintptr_t vaddr, unsigned flags, pid_t pid, unsigned code);
int PageCont(pid_t pid, int tid, int err);
int PageContErrno(pid_t pid, int tid, int sigcode);
uintptr_t PageWaitInfo(union sigval value, pid_t * ppid, int *ptid, pid_t * paspace_pid,
                       unsigned *pflags);
tProcess *ProcessCreate(pid_t parent_pid, void *lcp);
int ProcessDestroy(pid_t pid);
int ProcessDestroyAll(pid_t pid);
int ProcessCloseConnections(pid_t pid);
int ProcessExec(void *lcp, int *prcvid, int rcvid, int ppid);
int ProcessSwap(tProcess * parent, tProcess * child);
int ProcessShutdown(tProcess * prp, int exec);
void ProcessRestore(int rcvid, struct _thread_local_storage *tsp, void *frame, void *frame_base,
                    unsigned frame_size);
int ProcessBind(pid_t pid);
void *ProcessStartup(pid_t pid, int start);
void *QueryObject(unsigned type, unsigned index1, int subtype, unsigned index2, unsigned *next,
                  void *objbuf, size_t objsize);
void QueryObjectDone(void *);
struct _thread_local_storage *ThreadTLS(struct _thread_local_storage *tls, uintptr_t stackaddr,
                                        size_t stacksize, size_t guardsize, uintptr_t esp);
void KerextLock(void);
void KerextUnlock(void);
int KerextAmInKernel(void);
int KerextNeedPreempt(void);
int KerextSyncOwner(pid_t, int);
void KerextStatus(tThread * thp, int status);
void RebootSystem(int);
void ShutdownSystem(void);
int SysCpumode(int);
int CacheControl(void *base, size_t len, int flags);
int StackCont(pid_t pid, int tid, int err, struct _thread_attr *attr);
int StackWaitInfo(union sigval value, pid_t * ppid, int *ptid, struct _thread_attr *attr);
uintptr_t GetSp(tThread * thp);
int KerextThreadCtl(tProcess * prp, int tid, int32_t cmd, void *data);
void MemobjDestroyed(tPathMgrObject * obp, paddr_t start, paddr_t end, tProcess * prp, void *vaddr);
int KerextAddTraceEvent(int ev_class, int ev_code, void *data, int datalen);
int KerextAddTraceEventIOV(int ev_class, int ev_code, iov_t * iovs, int iovlen);
int KerextSlogf(int opcode, int severity, const char *fmt, ...);
//
// Kernel calls used by the idle thread
//
void kerext_idle(void *);
