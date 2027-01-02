# Bugs found in winsup/cygserver/sysv_sem.cc

[README.md](../README.md) explains this.

## exec() after semop() with SEM_UNDO gives the semaphore back while the program still runs

- Line 1286, medium, ran on Windows.
- Problem: Undo entries belong to a Windows process ID, and exec() in Cygwin starts a new Windows process and ends the old one. So semexit_myhook() applies the undo at exec(). On Linux and in POSIX, the new program inherits the semadj values, so the semaphore stays taken until it ends.
- Example: semop(-1, SEM_UNDO) on a semaphore with value 1, then execl() of a program that sleeps. Meanwhile GETVAL returns 1, so a second process can enter, expected 0.
- Fix: When a Windows process ends, check whether its Cygwin PID lives on with another Windows PID. If so, set un_proc to the new one and watch that process (ipcexit_hookthread() in bsd_helper.cc) instead of applying the undo.
- Run: `./run cygserver-sysv_sem/exec.c`
- Printed:

		BUG: the process that has the semaphore still runs after exec(): value is 1, expected 0

## semget() with IPC_CREAT | IPC_EXCL fails with EINVAL or EACCES instead of EEXIST

- Line 893, medium, ran on Windows.
- Problem: If the key exists, semget() checks the permissions and the number of semaphores before IPC_EXCL. So a program that looks for a free key, or opens the existing set after EEXIST, gets an error that it doesn't expect. Linux checks IPC_EXCL first, and so do msgget() and shmget() of cygserver.
- Example: semget (key, 3, IPC_CREAT | 0600), then semget (key, 5, IPC_CREAT | IPC_EXCL | 0600): errno is EINVAL, expected EEXIST.
- Fix: Move the check for IPC_CREAT and IPC_EXCL before ipcperm() and the check of nsems.
- Run: `./run cygserver-sysv_sem/excl.c`
- Printed:

		BUG: semget() with IPC_EXCL for a key that is used: -1 (Invalid argument), expected -1 (File exists)

## semctl() with IPC_RMID or IPC_SET fails with EACCES instead of EPERM for other users

- Line 655, medium, only read the code. The list has it at winsup/cygserver/sysv_msg.cc:459, because [that file](../cygserver-sysv_msg/bugs.md) has the same bug.
- Problem: ipcperm() in bsd_helper.cc returns EACCES if the caller is neither owner, creator nor administrator and wants to remove or change the set (IPC_M). POSIX and Linux demand EPERM here, and EACCES only for missing read or write permission. The fix belongs into bsd_helper.cc.
- Example: A normal user calls semctl (id, 0, IPC_RMID) on a set of another user: errno is EACCES, expected EPERM.
- Fix: Return EPERM instead of EACCES in the IPC_M branch of ipcperm() in winsup/cygserver/bsd_helper.cc.
- Also in: cygserver/sysv_msg.cc, cygserver/sysv_shm.cc
- Printed:

		ipcperm() says: if (mode & IPC_M) return (p->uid != perm->cuid && p->uid != perm->uid) ? EACCES : 0; semctl() returns that unchanged, and the DLL puts it into errno.

## semctl(SETALL) that fails with ERANGE has changed some semaphores

- Line 829, low, ran on Windows.
- Problem: SETALL checks each value just before it stores it. If a later one is larger than SEMVMX, the earlier ones are already set, and the undo entries of all processes for this set are deleted, although semctl() fails. Linux checks all values first and then changes nothing.
- Example: A set with the values 1 2 3, then SETALL of 7 8 40000: it returns ERANGE, but GETALL returns 7 8 3, expected 1 2 3.
- Fix: Check all values in a loop of its own first, and goto done2 with ERANGE if one is too large.
- Run: `./run cygserver-sysv_sem/setall.c`
- Printed:

		BUG: SETALL of 7 8 40000: -1 (Numerical result out of range), then the values are 7 8 3, expected -1 (Numerical result out of range) and 1 2 3

## semctl() with SETVAL or SETALL doesn't update sem_ctime

- Line 796, low, ran on Windows.
- Problem: Only IPC_SET and semget() set sem_ctime. Linux and POSIX also set it for SETVAL and SETALL, and Cygwin's own header calls it the "Last time changed by semctl ()".
- Example: semget(), 2 s later SETVAL, 2 s later SETALL: IPC_STAT still returns the sem_ctime of semget(), expected: the time of the last of these calls.
- Fix: Add semaptr->sem_ctime = time (NULL) to SETVAL and SETALL after the values are set.
- Run: `./run cygserver-sysv_sem/ctime.c`
- Printed:

		BUG: sem_ctime grew by 0 s with SETVAL and 0 s with SETALL, each 2 s later, expected about 2 and 2

## semop(), SETALL and IPC_SET fail with EINVAL instead of EFAULT for invalid pointers

- Line 1024, low, ran on Windows. The list has it at winsup/cygserver/sysv_msg.cc:818, because [that file](../cygserver-sysv_msg/bugs.md) has the same bug.
- Problem: For an unreadable address, ReadProcessMemory() fails with ERROR_PARTIAL_COPY (299), for which Cygwin's table has no errno, so win_copyin() in bsd_helper.cc returns its default, EINVAL. The fix belongs into bsd_helper.cc. GETALL and IPC_STAT, which write, correctly return EFAULT.
- Example: semop (id, (void `*)` 4096, 1): errno is EINVAL, expected EFAULT.
- Fix: Use EFAULT instead of EINVAL as the default in win_copyin() and win_copyout() in winsup/cygserver/bsd_helper.cc.
- Also in: cygserver/sysv_msg.cc, cygserver/sysv_shm.cc
- Run: `./run cygserver-sysv_sem/efault.c`
- Printed:

		BUG: semop() with an invalid pointer: Invalid argument, expected Bad address

## What else was checked

I read all of sysv_sem.cc with its helpers, the DLL's side and what I remember of FreeBSD's later fixes (I did not fetch its current source); neither the fork nor today's upstream has changed this file, so all bugs are upstream's. These worked as on Linux: EINTR, EIDRM after IPC_RMID, waiting for zero, the count after a waiter is killed, undo after SIGKILL if the process had called semget(), and the rollback of undo entries (by reading). Not settled: if a process is killed in the microseconds after its blocked semop() with SEM_UNDO was woken, the undo entry could be added after cleanup and the semaphore lost, but about 5000 aimed tries (killed.c) never showed it. Left out as too unusual: semop() with nsops 0 and semget() with a negative nsems for an existing key succeed (Linux: EINVAL), and an undo can raise a value to 32768, above SEMVMX.
