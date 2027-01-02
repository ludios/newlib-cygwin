# Bugs found in winsup/cygserver/sysv_msg.cc

[README.md](../README.md) explains this.

## msgrcv() returns 4294967295 instead of -1 for every error, and doesn't set errno

- Line 1195, high, ran on Windows.
- Problem: cygserver's msgrcv() leaves td->td_retval[0] alone if it fails, and relies on the constructor of class thread to have set it to -1. That constructor (winsup/cygwin/local_includes/cygserver_ipc.h) assigns the int -1 to a 64-bit union, which only sets the low 32 bits. So the DLL gets 4294967295 as a ssize_t, doesn't recognize it as -1, returns it to the program and leaves errno unchanged.
- Example: msgrcv (id, &m, 8, 0, IPC_NOWAIT) of an empty queue returns 4294967295 with errno 0, expected -1 with ENOMSG. The same happens with E2BIG, EINTR, EINVAL, EIDRM and EFAULT. `if (msgrcv (...) == -1)` never notices an error, and a program that uses the result as a length reads far beyond its buffer.
- Fix: In the constructor of class thread in cygserver_ipc.h, assign a 64-bit value: td_retval[0] = td_retval[1] = (ssize_t) (`_init_m1` ? -1 : 0).
- Run: `./run cygserver-sysv_msg/rcverr.c`
- Printed:

		BUG: msgrcv() of an empty queue with IPC_NOWAIT: returned 4294967295, errno 0, expected -1, 35 (No message of desired type)

## msgrcv() with a negative type returns the oldest matching message, not the lowest type

- Line 1021, high, ran on Windows.
- Problem: With msgtyp < 0, POSIX and Linux return the first message of the lowest type that is at most |msgtyp|. The loop stops at the first message whose type is at most |msgtyp|, whatever other types are in the queue. So programs that use types as priorities get their messages in the wrong order.
- Example: Send messages of the types 3, 1, 2, then call msgrcv (id, &m, size, -5, IPC_NOWAIT) three times: it returns the types 3, 1, 2, expected 1, 2, 3. With msgtyp LONG_MIN, -msgtyp overflows, and no message is ever found, while Linux treats it like -LONG_MAX.
- Fix: If msgtyp < 0, first go through the whole queue for the lowest type that is at most |msgtyp| (taking LONG_MAX for LONG_MIN), then remove the first message of exactly that type.
- Run: `./run cygserver-sysv_msg/negtype.c`
- Printed:

		BUG: sent the types 3 1 2, msgrcv (-5) returned 3 1 2, expected 1 2 3

## msgsnd() with IPC_NOWAIT fails with EAGAIN although the queue has room

- Line 686, medium, ran on Windows.
- Problem: While msgsnd() copies a message from the sender, 8 bytes at a time by default, the queue is marked with MSG_LOCKED. Another msgsnd() to this queue treats that like a full queue, and with IPC_NOWAIT fails with EAGAIN. Programs take EAGAIN for a full queue, and may drop the message.
- Example: Two processes call msgsnd() with 500 bytes and IPC_NOWAIT at the same time, and the queue is empty and has room for 2048 bytes. In 201 to 241 of 300 rounds, one of them fails with EAGAIN, expected 0 (Linux: 0).
- Fix: Copy the type and the text into a malloc'ed buffer before taking msq_mtx (after checking msgsz against msginfo.msgmax), and fill the segments from it under the lock. Then copying no longer needs MSG_LOCKED.
- Run: `./run cygserver-sysv_msg/nowait.c`
- Printed:

		BUG: two senders, an empty queue with room for both: msgsnd() with IPC_NOWAIT failed with EAGAIN 241 times in 300 rounds, expected 0

## A waiting msgsnd() can put its message into a new queue after IPC_RMID

- Line 747, medium, ran on Windows.
- Problem: After waiting, msgsnd() only checks msg_qbytes == 0 to see whether its queue was removed. If several senders wait, msgget() can reuse the slot before all of them have woken up. The late ones then send into the new queue, without a check of its permissions, and return 0. After a timeout of the wait (line 729), it doesn't check at all.
- Example: 12 processes wait in msgsnd() on a full queue, one process removes the queue, and another one calls msgget (IPC_PRIVATE) in a loop. Some senders return 0, and their messages are in the new queue, expected EIDRM for all of them. It took between 1 and 13 rounds in most runs.
- Fix: After msleep(), also if it timed out, fail with EIDRM if msg_qbytes is 0 or msg_perm.seq != IPCID_TO_SEQ(uap->msqid), as msgrcv() does in line 1104.
- Run: `T=80 ./run cygserver-sysv_msg/reuse.c`
- Printed:

		BUG: round 13: 2 of 12 senders returned 0 after their queue was removed, and 2 messages were in the new queue, which isn't theirs, expected 0. Another error: none

## msgrcv() returns 2 and msgsnd() 3 if cygserver refuses the request or ends

- Line 938, medium, ran on Windows.
- Problem: This is in the DLL's part of the calls (winsup/cygwin/msg.cc and local_includes/cygserver_msg.h), before or after this file's functions run. Request and result share a union, and rcvval() returns it even if cygserver sent no result, so the program gets the number of the operation from the request. If the reply can't be read, the error is recorded, but retval() still returns that number, too.
- Example: With more processes than kern.srv.process_cache_size (62 by default) using cygserver, msgrcv() in one more process returns 2 with errno 0, expected -1 with EAGAIN. If cygserver ends while msgrcv() waits, that returns 2, too, as if 2 bytes had arrived. msgsnd() returns 3 in that case.
- Fix: In winsup/cygwin/msg.cc (and sem.cc, shm.cc), treat a request as failed if request.error_code () isn't 0, instead of only comparing the result with -1.
- Also in: sem.cc, shm.cc
- Run: `./run cygserver-sysv_msg/gone.c`
- Printed:

		BUG: msgrcv() of an empty queue, with a full process cache: returned 2, errno 0, expected -1, 11

## msgsnd() waits forever if the message is larger than all segments together

- Line 694, medium, ran on Windows.
- Problem: msgsnd() only compares the size with msg_qbytes, not with msginfo.msgmax, which is msgseg * msgssz (16384 by default). If only kern.ipc.msgmnb was raised, a message between the two limits needs more segments than exist. So msgsnd() waits forever, and MSG_LOCKED keeps all other senders of the queue waiting, too.
- Example: With "kern.ipc.msgmnb 65535" in cygserver.conf, msgsnd() of 20000 bytes into an empty queue waits until a signal comes, and with IPC_NOWAIT always fails with EAGAIN. Expected: EINVAL.
- Fix: Fail with EINVAL if msgsz > msginfo.msgmax, next to the comparison with msg_qbytes in line 680.
- Run: `./run cygserver-sysv_msg/toobig.c`
- Printed:

		BUG: msgsnd() of 20000 bytes into an empty queue returned -1, after waiting until a signal came, expected -1, Invalid argument

## MSG_INFO counts messages that are long gone, so ipcs shows wrong numbers

- Line 440, medium, ran on Windows.
- Problem: msg_info.msg_num and msg_tot only go down at the end of a successful msgrcv(). IPC_RMID frees the messages of the queue without subtracting them, and so does a msgrcv() that fails with EFAULT. With MSG_NOERROR, msgrcv() subtracts only the shortened size.
- Example: Create a queue, send 100 bytes, and remove the queue, ten times. msgctl (0, MSG_INFO, &info) then still counts 10 messages and 1000 bytes until cygserver is restarted, expected 0 and 0.
- Fix: Subtract 1 and msghdr->msg_ts where a message leaves the queue: in the loop of IPC_RMID (line 433), and in msgrcv() in line 1118 instead of line 1186.
- Run: `./run cygserver-sysv_msg/info.c`
- Printed:

		BUG: 10 queues with a message of 100 bytes each were removed: MSG_INFO still counts 10 messages with 1000 bytes, expected 0 and 0

## msgctl() fails with EACCES instead of EPERM if the user may not change the queue

- Line 459, medium, ran on Windows.
- Problem: POSIX and Linux want EPERM if somebody other than the owner calls IPC_SET or IPC_RMID, or if a normal user raises msg_qbytes. suser() and the IPC_M part of ipcperm() in winsup/cygserver/bsd_helper.cc return EACCES, and msgctl() passes that on. FreeBSD's suser() returns EPERM.
- Example: As a normal user, msgctl (id, IPC_SET, &ds) with a larger msg_qbytes than before fails with errno 13 (EACCES), expected 1 (EPERM). Only this case was run; IPC_SET and IPC_RMID by another user take the IPC_M branch of ipcperm(), which also returns EACCES.
- Fix: In bsd_helper.cc, return EPERM in suser() and in the IPC_M branch of ipcperm(). This also fixes semctl() and shmctl(), which use the same functions.
- Also in: cygserver/sysv_sem.cc, cygserver/sysv_shm.cc
- Run: `./run cygserver-sysv_msg/perm.c`
- Printed:

		BUG: msgctl (IPC_SET) with a larger msg_qbytes, as a normal user: -1, errno 13 (Permission denied), expected -1, 1 (Operation not permitted)

## cygserver panics when it is stopped while programs use message queues

- Line 257, low, ran on Windows.
- Problem: main() in cygserver.cc calls ipcunload(), and so msgunload(), before request_queue.stop(). So the queues are freed and msq_mtx is destroyed while requests still run and new ones come in. The next mtx_lock() waits for a NULL handle, panics, and ends cygserver with status 1, and the clients lose their connections, which makes msgrcv() and msgsnd() return 2 and 3 (see the bug about that).
- Example: Send SIGTERM to cygserver while 4 processes send and receive messages: it ended with status 1 in 10 of 10 rounds, expected a normal shutdown with status 0.
- Fix: In main() of cygserver.cc, first wake up the waiting requests with wakeup_all(), then call request_queue.stop(), and only then free everything with the rest of ipcunload().
- Also in: cygserver/sysv_sem.cc
- Run: `T=150 ./run cygserver-sysv_msg/stop.c`
- Printed:

		BUG: cygserver, stopped with SIGTERM while 4 processes used a queue, ended with status 1 in 10 of 10 rounds, and did not end within 10 s in 0, expected 0. Its last words: cygserver: wait for msq in 28888 failed, 6

## msgctl (IPC_STAT) with an invalid pointer returns 0 instead of -1 with EFAULT

- Line 495, low, ran on Windows.
- Problem: msgctl() sets td_retval[0] to 0 before it copies the result to the program. If the copy fails, cygserver sends the error together with the return value 0. The DLL only looks at the return value, so the call seems to have worked, and errno isn't set.
- Example: msgctl (id, IPC_STAT, NULL) returns 0, expected -1 with EFAULT. A pointer to unmapped or read-only memory gives the same result. semctl() and shmctl() do it right.
- Fix: Set td_retval[0] only after the copyout() in line 499 has worked.
- Run: `./run cygserver-sysv_msg/statptr.c`
- Printed:

		BUG: msgctl (IPC_STAT) with a NULL pointer returned 0, errno 0, expected -1, 14 (Bad address)

## msgctl (IPC_STAT) can return the data of a removed queue or of another one

- Line 499, low, ran on Windows.
- Problem: msgctl() releases msq_mtx, and then copies directly from the shared msqid_ds to the program. In between, others can remove the queue, and msgget() can reuse the slot. Then the call succeeds with msg_qbytes 0, or with the data of a queue that the caller may have no permission to read.
- Example: 4 processes call IPC_STAT while another one keeps removing and creating the queue. 77 of 154399 successful calls returned a removed queue, and 1 another queue, expected EINVAL or the data from before. FreeBSD copies the structure under the lock.
- Fix: In case IPC_STAT, copy `*msqptr` to the local msqbuf while the lock is held, and give msqbuf to copyout().
- Run: `T=60 ./run cygserver-sysv_msg/stat.c`
- Printed:

		BUG: of 154399 calls of msgctl (IPC_STAT) that succeeded, 77 returned the data of a removed queue, and 1 those of another queue, expected 0 (2516 queues)

## msgsnd() and msgctl (IPC_SET) with an invalid pointer fail with EINVAL, not EFAULT

- Line 818, low, ran on Windows.
- Problem: For unmapped memory, ReadProcessMemory() fails with ERROR_PARTIAL_COPY. Cygwin's table of errors has no entry for that, so win_copyin() in winsup/cygserver/bsd_helper.cc returns its default, EINVAL. copyout() is right, as WriteProcessMemory() fails with ERROR_NOACCESS, which becomes EFAULT.
- Example: msgsnd (id, NULL, 1, IPC_NOWAIT) fails with errno 22 (EINVAL), expected 14 (EFAULT). msgctl (id, IPC_SET, NULL), semop (id, NULL, 1), and semctl() and shmctl() with IPC_SET do the same.
- Fix: In win_copyin() and win_copyout() in bsd_helper.cc, return EFAULT for ERROR_PARTIAL_COPY, e.g. by passing EFAULT instead of EINVAL as the default.
- Also in: cygserver/sysv_sem.cc, cygserver/sysv_shm.cc
- Run: `./run cygserver-sysv_msg/efault.c`
- Printed:

		BUG: msgsnd() with a NULL pointer returned -1, errno 22 (Invalid argument), expected -1, 14 (Bad address)

## cygserver doesn't start with kern.ipc.msgseg above 32767, though 65535 is documented as the maximum

- Line 192, low, ran on Windows.
- Problem: cygserver.conf says "Max: 65535" for kern.ipc.msgseg, and the table of limits in winsup/cygserver/bsd_helper.cc accepts that. But the segments are linked with short indexes, so msginit() panics above 32767, and cygserver ends at once.
- Example: Put "kern.ipc.msgseg 40000" into cygserver.conf and start cygserver: it ends with "msginfo.msgseg > 32767", expected to start, or the documented limit to be right.
- Fix: Change the maximum to 32767 in tunable_params in bsd_helper.cc, and in the comment in cygserver.conf.
- Run: `./run cygserver-sysv_msg/msgseg.c`
- Printed:

		BUG: cygserver with "kern.ipc.msgseg 40000" ended, expected to start, as cygserver.conf says "Max: 65535". Its output: cygserver: msginfo.msgseg > 32767

## What else was checked

I read the whole file with its helpers, headers, the DLL's side (msg.cc) and the callers, and ran every reported bug on Windows with the unchanged DLL; where Linux can run the same program, it passes there. Suspicions that turned out wrong: messages or segments leaking when clients are killed while copying, many waiting receivers blocking a sender (cygserver adds threads), and uninitialized nanoseconds in IPC_STAT. I left out msgrcv() with a size of (size_t) -1, which Linux refuses, and that msgsnd() and msgrcv() aren't cancellation points, which is a TODO in thread.cc. Not settled: an earlier version of stop.c, which had no time limit for the shutdown, once hung until it was killed after 100 s, and I could not reproduce that in 6 more runs.
