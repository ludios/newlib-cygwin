# Bugs found in winsup/cygserver/sysv_sem.cc

[README.md](../README.md) explains this.

## SEM_UNDO is ignored if the process itself never called semget(), e.g. in a fork() child

- Line 1193, high, ran on Windows.
- Problem: semop() records the undo entry, but only semget() (line 970) and shmat() make cygserver watch for the end of the calling process. So if a child that inherited the semid, or a program that got it in another way, ends while it holds the semaphore, nothing gives it back, and everybody else waits forever. Its undo structure is never freed either, so after 30 such processes, semop() with SEM_UNDO fails with ENOSPC for all processes until cygserver restarts.
- Example: Parent: semget(), SETVAL 1, fork(). Child: semop(-1, SEM_UNDO), exit. Then GETVAL returns 0, expected 1. After 30 such children, the next semop() with SEM_UNDO returns ENOSPC, expected success.
- Fix: Call ipcexit_creat_hookthread (td) in semop(), too, if do_undos is set, before the undo entries are added. Keep two threads of one process from creating two hook threads at once (semget() holds Giant for that).
- Run: `./run cygserver-sysv_sem/undo.c`
- Printed:

		BUG: a child took the semaphore with SEM_UNDO (status 0) and exited: value is 0, expected 1

## semop() decrements the winner's wait count in the wrong semaphore after another set was removed

- Line 1171, high, ran on Windows.
- Problem: IPC_RMID moves the semaphores of all newer sets down in the array, but semop() still uses the semptr from before msleep() when it does semncnt-- or semzcnt--. So another semaphore loses a waiter in its count, and the right one keeps one too many. As semop() only wakes waiters if the count isn't 0, a process that waits for the other semaphore then sleeps forever although the semaphore is free.
- Example: Create sets A, B, C; one process waits in semop(-1) for B, one for C; remove A; semop(+1) on B, then on C. The process that waits for C never wakes up, and GETVAL of C is 1. Expected: it goes on.
- Fix: After msleep() and the check that the set still exists, compute it again: semptr = &semaptr->sem_base[sopptr->sem_num]. FreeBSD did the same later.
- Run: `./run cygserver-sysv_sem/moved.c`
- Printed:

		BUG: after semop (+1), the process that waits for C still sleeps after 5 s (value of C: 1), expected: goes on

## cygserver deadlocks if a process with SEM_UNDO ends while another calls semop() with SEM_UNDO

- Line 1327, high, ran on Windows.
- Problem: semop(), SETVAL, SETALL and IPC_RMID lock the mutex of the set first and then the global undo mutex sem_mtx. semexit_myhook(), which runs when a process ends, holds sem_mtx while it locks the mutex of the set. If both happen at once, they wait for each other forever, and then all calls for this set hang, as well as everything with undo entries in all other sets, until cygserver is killed.
- Example: Three processes call semop(+1, SEM_UNDO) and semop(-1, SEM_UNDO) in a loop, while others call semop(-1, SEM_UNDO) on the same set and exit. After 19 to 116 exits, every semop() hangs. cygserver -d shows that one thread has semid[0] and wants sem, and the other one has sem and wants semid[0].
- Fix: In semexit_myhook(), take the undo structure out of the list under sem_mtx, release sem_mtx, and only then lock each set, as FreeBSD does. Entries whose set was removed meanwhile must then be skipped instead of causing a panic(), e.g. by storing the sequence number in each entry.
- Run: `T=60 ./run cygserver-sysv_sem/exitlock.c`
- Printed:

		BUG: after 80 exits and 8302 pairs of semop(), all semop() calls have been hanging for 5 s

## IPC_RMID at the same time as other calls mixes up the semaphores of unrelated sets

- Line 666, high, ran on Windows.
- Problem: IPC_RMID moves the semaphores of all newer sets and changes their sem_base, semtot and semtots, but only holds the mutex of the set that it removes. semget() changes the same variables under another mutex (Giant), and semop() and semctl() on other sets only hold the mutex of their own set. So sets end up sharing memory, and values get lost or overwritten.
- Example: Six processes each create a private set of 5 semaphores, use SETALL, 5 semop() calls and GETALL on it, and remove it, in a loop. After some 40 to 1000 rounds, they read values of other processes' sets, expected: always their own.
- Fix: Let IPC_RMID hold Giant, as semget() does, and also the mutexes of all sets that it moves while it moves them (FreeBSD does that in sem_remove()). Let semget() hold the mutex of the new set while it fills it in.
- Run: `T=60 ./run cygserver-sysv_sem/rmrace.c`
- Printed:

		BUG: round 732: my semaphores have the values 1001 1002 1002 1003 1004, expected 5001 5002 5003 5004 5005

## semctl(GETALL) overflows cygserver's heap if the set is replaced by a larger one

- Line 753, high, ran on Windows.
- Problem: GETALL allocates the array by the sem_nsems that it reads before it locks the set and checks the semid. If the slot gets a new, larger set in between, and the semid is that of the new set, the loop then writes up to 60 values into a block for 1. Identifiers are easy to predict (the next one is the old one + 0x10000), so any local user can destroy the heap of cygserver, which normally runs as SYSTEM, and at least crash it.
- Example: One process keeps creating and removing a set of 1 and then one of 60 semaphores, while 8 others call semctl (id + 0x10000, 0, GETALL). cygserver aborts within 0.1 s, expected: it goes on. If both sets have 60 semaphores, it survives the same test for 15 s.
- Fix: Do it as SETALL does: lock, semvalid(), remember the number, unlock, allocate, lock, semvalid() again and compare the number. semget() must hold the mutex of the set while it fills it in, because it sets the sequence number before sem_nsems.
- Run: `T=60 ./run cygserver-sysv_sem/getall.c`
- Printed:

		BUG: cygserver has died after 0.1 s (status 0x6), expected: still runs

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

## semctl() can release the mutex that another thread of the same process holds

- Line 849, low, ran on Windows.
- Problem: After GETALL, IPC_STAT or a failed copyin(), semctl() has already unlocked the set, or never locked it. At done2 it unlocks again if mtx_owned() says so, but that only compares process IDs, so it is also true while a semop() of another thread of the process holds the mutex. Then two calls change the set at once, so semop() isn't atomic anymore and changes can get lost.
- Example: One thread loops in semctl (GETALL), another one in a semop() that tries to take semaphores 0 and 1 and always fails, as 1 is never free. Another process takes semaphore 0, which is always free, with IPC_NOWAIT, and sometimes gets EAGAIN, expected: success. It takes some hundred to some thousand tries with cygserver -d, whose output makes it slower; without -d, it did not happen in a minute.
- Fix: Remember in a local variable of semctl() whether this call holds the mutex, and use that at done2 instead of mtx_owned().
- Run: `T=60 ./run cygserver-sysv_sem/threads.c`
- Printed:

		BUG: taking a free semaphore, try 652: Resource temporarily unavailable, expected success

## What else was checked

I read all of sysv_sem.cc with its helpers, the DLL's side and what I remember of FreeBSD's later fixes (I did not fetch its current source); neither the fork nor today's upstream has changed this file, so all bugs are upstream's. These worked as on Linux: EINTR, EIDRM after IPC_RMID, waiting for zero, the count after a waiter is killed, undo after SIGKILL if the process had called semget(), and the rollback of undo entries (by reading). Not settled: if a process is killed in the microseconds after its blocked semop() with SEM_UNDO was woken, the undo entry could be added after cleanup and the semaphore lost, but about 5000 aimed tries (killed.c) never showed it. Left out as too unusual: semop() with nsops 0 and semget() with a negative nsems for an existing key succeed (Linux: EINVAL), and an undo can raise a value to 32768, above SEMVMX.
