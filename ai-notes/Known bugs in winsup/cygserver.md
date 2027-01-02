# cygserver

[Known bugs in winsup](../Known%20bugs%20in%20winsup.md) explains this list.

## winsup/cygserver/process.cc

[Programs and details](../../prime/bugs/cygserver-process/bugs.md)

- 325 (medium): With more than 62 processes, cygserver doesn't notice that most of them have ended. Fix: Declare an array pcache_wait_t p[5] before the loop, next to main_wait_array, and give each thread the address of its own element. [cache.c]

## winsup/cygserver/sysv_msg.cc

[Programs and details](../../prime/bugs/cygserver-sysv_msg/bugs.md)

- 1021 (high): msgrcv() with a negative type returns the oldest matching message, not the lowest type. Fix: If msgtyp < 0, first go through the whole queue for the lowest type that is at most |msgtyp| (taking LONG_MAX for LONG_MIN), then remove the first message of exactly that type. [negtype.c]
- 686 (medium): msgsnd() with IPC_NOWAIT fails with EAGAIN although the queue has room. Fix: Copy the type and the text into a malloc'ed buffer before taking msq_mtx (after checking msgsz against msginfo.msgmax), and fill the segments from it under the lock. Then copying no longer needs MSG_LOCKED. [nowait.c]
- 694 (medium): msgsnd() waits forever if the message is larger than all segments together. Fix: Fail with EINVAL if msgsz > msginfo.msgmax, next to the comparison with msg_qbytes in line 680. [toobig.c]
- 440 (medium): MSG_INFO counts messages that are long gone, so ipcs shows wrong numbers. Fix: Subtract 1 and msghdr->msg_ts where a message leaves the queue: in the loop of IPC_RMID (line 433), and in msgrcv() in line 1118 instead of line 1186. [info.c]
- 459 (medium): msgctl() fails with EACCES instead of EPERM if the user may not change the queue. Fix: In bsd_helper.cc, return EPERM in suser() and in the IPC_M branch of ipcperm(). This also fixes semctl() and shmctl(), which use the same functions. Also reported for cygserver/sysv_sem.cc:655. Also in cygserver/sysv_shm.cc. [perm.c]
- 257 (low): cygserver panics when it is stopped while programs use message queues. Fix: In main() of cygserver.cc, first wake up the waiting requests with wakeup_all(), then call request_queue.stop(), and only then free everything with the rest of ipcunload(). Also in cygserver/sysv_sem.cc. [stop.c]
- 818 (low): msgsnd() and msgctl (IPC_SET) with an invalid pointer fail with EINVAL, not EFAULT. Fix: In win_copyin() and win_copyout() in bsd_helper.cc, return EFAULT for ERROR_PARTIAL_COPY, e.g. by passing EFAULT instead of EINVAL as the default. Also reported for cygserver/sysv_sem.cc:1024. Also in cygserver/sysv_shm.cc. [efault.c]
- 192 (low): cygserver doesn't start with kern.ipc.msgseg above 32767, though 65535 is documented as the maximum. Fix: Change the maximum to 32767 in tunable_params in bsd_helper.cc, and in the comment in cygserver.conf. [msgseg.c]

## winsup/cygserver/sysv_sem.cc

[Programs and details](../../prime/bugs/cygserver-sysv_sem/bugs.md)

- 1286 (medium): exec() after semop() with SEM_UNDO gives the semaphore back while the program still runs. Fix: When a Windows process ends, check whether its Cygwin PID lives on with another Windows PID. If so, set un_proc to the new one and watch that process (ipcexit_hookthread() in bsd_helper.cc) instead of applying the undo. [exec.c]
- 893 (medium): semget() with IPC_CREAT | IPC_EXCL fails with EINVAL or EACCES instead of EEXIST. Fix: Move the check for IPC_CREAT and IPC_EXCL before ipcperm() and the check of nsems. [excl.c]
- 829 (low): semctl(SETALL) that fails with ERANGE has changed some semaphores. Fix: Check all values in a loop of its own first, and goto done2 with ERANGE if one is too large. [setall.c]
- 796 (low): semctl() with SETVAL or SETALL doesn't update sem_ctime. Fix: Add semaptr->sem_ctime = time (NULL) to SETVAL and SETALL after the values are set. [ctime.c]
- Listed elsewhere: 655 (cygserver/sysv_msg.cc:459, perm.c), 1024 (cygserver/sysv_msg.cc:818, efault.c).
