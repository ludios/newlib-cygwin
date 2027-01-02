# Bugs found in winsup/cygwin/flock.cc

[README.md](../README.md) explains this.

## Two or more processes waiting for an abandoned flock() or fcntl() lock hang forever

- Line 1356, high, ran on Windows.
- Problem: A lock exists as long as its named event exists and isn't signalled. If the last owner ends without signalling the event, only the disappearance of the event tells the waiters. But each waiter keeps the event open until it holds the file's mutex again, so two waiters keep it alive for each other forever (fcntl() waiters also spin with a timeout of 0).
- Example: A shell script takes a lock with flock 9 and then runs exec ping.exe with the descriptor 9 open; two others wait with flock -w 15 9. Ping ends after 3 s, but neither of the two gets the lock in 15 s (one waiter alone gets it at once). The same happens if the owner is ended with TerminateProcess() (abandoned.c), or if two Cygwin processes that share the lock after fork() close it at the same moment, since each sees the other's handle and doesn't signal (sharedexit.c).
- Fix: Don't let waiters keep the lock's own event open: let them wait for a separate event per file that each unlock signals, still with the timeout of 100 ms. Then a lock's event disappears with its last owner.
- Run: `T=60 ./run flock/nativelock.sh`
- Printed:

		BUG 2 waiters: no lock after 15 s, though the Windows program that had it has ended, expected to get it. Also abandoned.c (T=100): BUG flock, TerminateProcess (), 2 waiters: 0 of them got the lock within 5 s after the holder's end, expected 2. And sharedexit.c (T=100), with only Cygwin processes: BUG in 3 of 142 rounds, two waiters didn't get the lock within 4 s after all who had it ended, expected 0

## system(), popen() and spawnv() release the caller's fcntl() lock if its descriptor has O_CLOEXEC

- Line 377, high, ran on Windows.
- Problem: A spawned child gets a copy of the parent's list of locks, with inherited event handles. For descriptors with FD_CLOEXEC, fixup_after_exec() calls del_my_locks (after_exec), which deletes the POSIX locks like close() does and signals their events. This happens before fixup_lockf_after_exec() would drop the child's copies quietly, so the parent's lock is gone for everybody, and the parent doesn't notice.
- Example: fd = open (file, O_RDWR | O_CLOEXEC); fcntl (fd, F_SETLK, write lock); system ("true"); Then another process can lock the file. Expected: the lock stays until the parent unlocks it or closes the file. posix_spawn() and fork() with exec() are fine.
- Fix: In del_my_locks(), if it is called after_exec in a process that was spawned (`_CH_SPAWN`, not `_CH_EXEC)`, only close the handles of POSIX locks with close_lock_obj(), as after fork().
- Run: `./run flock/spawned.c`
- Printed:

		BUG system(), O_CLOEXEC: locked before: 1, after: 0, expected: 1 and 1

## flock() locks the wrong file if the file is deleted and created again during open()

- Line 1110, high, ran on Windows.
- Problem: Locks belong to the inode number that get_ino() returns. fhandler_base::open_fs() in fhandler/disk_file.cc takes it from path_conv, which looked at the file before it was opened. If another process deletes and recreates the file in between, the descriptor refers to the new file, but its locks go to the number of the old one, so two processes have an exclusive lock at the same time.
- Example: Four processes use a lock file in the usual way: open (O_CREAT), flock (LOCK_EX), compare fstat() with stat() and retry if they differ, do the work, unlink(), close(). Sometimes two are in the critical section at once; on Linux never.
- Fix: In fhandler_base::open_fs() in fhandler/disk_file.cc, set ino from pc.get_ino_by_handle (get_handle ()) instead of pc.get_ino ().
- Also in: fhandler/disk_file.cc
- Run: `T=90 ./run flock/lockfile.c 55`
- Printed:

		BUG in 4 of 3210 rounds, another process was in the critical section, too, expected 0. With a DLL that takes the number from the handle: 0 of 3156 rounds; debug output of that DLL also showed stale numbers, e.g. "stale inode B000000094168, real one 2B000000094326".

## A child's flock() and its parent's system() or exec() deadlock forever

- Line 847, medium, ran on Windows.
- Problem: create_lock_obj() starts a thread in the parent and waits for it without a limit, while it holds the file's mutex. During system() etc., the parent holds the lock of the cygheap, which this thread needs, until the new program is ready, and that one waits for the file's mutex in del_my_locks (after_exec). After exec(), the thread can't even start until the DLL is initialized, and the initialization waits for the same mutex in fixup_lockf_after_exec().
- Example: A process opens a file with O_CLOEXEC and forks; the child calls flock (fd, LOCK_EX) and flock (fd, LOCK_UN) in a loop; the parent calls system ("true"). The first call never returns. The same happens if a process with an fcntl() lock on a file calls exec() while its child uses flock() on the same file (execs.c): the new program never starts.
- Fix: Release the file's mutex before waiting for the thread in the parent, and let create_lock_in_parent() take the mutex itself while it changes the list.
- Run: `T=60 ./run flock/spawnhang.c`
- Printed:

		BUG 0 of 200 calls of system() returned, then none for 10 s, expected all. And T=60 ./run flock/execs.c: BUG 0 of 20 programs started within 20 s, expected all. In both cases, gdb showed the threads waiting as described.

## exec() releases the process's fcntl() locks, for a moment or for good

- Line 377, medium, ran on Windows.
- Problem: After exec() has started the new program, the old process calls close_all_files(). That deletes its copies of the POSIX locks and signals their events, although the locks now belong to the new program. If this happens before the new program has created its own lock objects, a waiting process gets the lock, too. If the new program is a Windows program, the lock is gone for the rest of its run.
- Example: A process with a write lock calls exec() again and again, while another one waits with fcntl (F_SETLKW). The waiter sometimes gets the lock before the owner ends; on Linux never. With exec() of ping.exe, the lock is always free right away (execnative.c), while a flock() lock is kept.
- Fix: In del_my_locks(), if have_execed is set, only close the handles of POSIX locks without signalling them, and if the new program isn't a Cygwin program, leave these locks alone until the process ends.
- Run: `T=100 ./run flock/execrace.c`
- Printed:

		BUG in 6 of 149 rounds of 10 calls of exec(), another process got the lock before its owner ended, expected 0. With a DLL that doesn't signal in this case: 0 of 150 rounds. And ./run flock/execnative.c: BUG fcntl(): before exec(): locked, after: free, expected locked, locked

## fcntl (F_SETLKW) fails with EDEADLK although there is no deadlock

- Line 1286, medium, ran on Windows.
- Problem: The deadlock check only looks at whether anybody else has the event of one of this process's own locks on the file open. That is so whenever another process waits for any of these locks, even if the process that blocks us waits for nobody. For OFD locks it is already so if the process has a child, because children inherit the events.
- Example: Process A has byte 1, we have byte 0, B waits for byte 0. Our F_SETLKW for byte 1 fails with EDEADLK at once; expected: it waits until A ends. F_OFD_SETLKW fails in the same way if we have any OFD lock on the file and a child that does nothing. The notes only mention several threads with OFD locks.
- Fix: Remove this check, at least for OFD locks, for which Linux has none. For POSIX locks, otherwise record in shared memory who waits for whom, and follow that chain.
- Run: `./run flock/deadlock.c`
- Printed:

		BUG F_SETLKW, while another process waits for a lock of this one: -1 (Resource deadlock avoided), expected 0

## fcntl (F_SETLK) changes the caller's l_type, and fails with EFAULT if it's constant

- Line 960, medium, ran on Windows.
- Problem: fhandler_base::fcntl() in fhandler/base.cc tells lock() the kind of lock by writing F_POSIX or F_OFD into l_type of the caller's struct flock, and never restores it. So a constant struct gives EFAULT, and otherwise l_type has another value after the call. As it also masks l_type with 3, invalid types aren't noticed, and e.g. 0x77 unlocks.
- Example: static const struct flock fl = { .l_type = F_WRLCK, .l_len = 1 }; fcntl (fd, F_SETLK, &fl) returns -1 with EFAULT, expected 0. With a variable, l_type is 66 after the call instead of F_WRLCK (2). With l_type 0x77, the call returns 0, expected EINVAL.
- Fix: In fhandler_base::fcntl() in fhandler/base.cc, check l_type, set the flag in a local copy of the struct, and copy the result back only for F_GETLK and F_OFD_GETLK.
- Also in: fhandler/base.cc
- Run: `./run flock/constant.c`
- Printed:

		BUG fcntl (F_SETLK) with a static const struct flock: -1 (Bad address), expected 0

## After the parent unlocks, a child's F_OFD_SETLK succeeds without locking, or aborts the child

- Line 1461, medium, ran on Windows.
- Problem: After fork(), the child has its own copy of the list of OFD locks. Nobody removes an entry from it when the parent unlocks or splits that lock, although its event is signalled. lf_setlock() takes such an entry for a real lock that covers the new one, and returns 0 without creating a lock. lf_clearlock() splits it again and tries to create an event that the parent has already created, which ends in api_fatal().
- Example: The parent locks bytes 0-99 with F_OFD_SETLK, forks, and unlocks them. The child's F_OFD_SETLK of bytes 10-19 returns 0, but another open file can then lock the same bytes. Or parent and child both unlock bytes 50-99: the child dies with "fatal error - NtCreateEvent(lock): 0xC0000035" (staleabort.c).
- Fix: At the start of lf_setlock() and lf_clearlock(), drop the OFD and BSD entries of this process whose events are signalled, as delete_lock_in_parent() does. To prevent the abort as well, take over an existing event of the same open file that isn't signalled instead of calling api_fatal().
- Run: `./run flock/stale.c`
- Printed:

		BUG the child's lock returned 0, then the same lock of another open file returned 0, expected 0 and -1. And ./run flock/staleabort.c: BUG the child's fcntl (F_OFD_SETLK, F_UNLCK): wait status 0x1, expected 0

## F_OFD_SETLK in a parent doesn't unlock a range that its child has locked

- Line 723, medium, ran on Windows.
- Problem: create_lock_in_parent() puts the locks of a child at the head of the parent's list. But lf_findoverlap() expects the locks of one owner to be sorted by their start, and stops at the first one that starts behind the wanted range. So the parent doesn't find earlier ranges: unlocking does nothing and still returns 0, and a changed lock is added beside the old one.
- Example: After fork(), the child locks bytes 0-9 and then 20-29 with F_OFD_SETLK. The parent unlocks 0-9 through the same descriptor: it returns 0, but others still can't lock these bytes. If the child locks the two ranges in the opposite order, it works.
- Fix: In create_lock_in_parent(), insert the new lock before the first entry of the list whose lf_start is larger, instead of at the head.
- Run: `./run flock/order.c`
- Printed:

		BUG child locked [0,10), then [20,30): before: others can lock [0,10): 0, [20,30): 0; parent's F_UNLCK of [0,10) returned 0, after that: 0, 0, expected 1, 0

## Mandatory locks with a negative l_len lock the wrong bytes, and l_len 0 often fails

- Line 2038, medium, ran on Windows.
- Problem: If l_len is negative, mand_lock() subtracts it from the offset, which moves the range forward instead of back. If l_len is 0, it uses a length of UINT64_MAX, which Windows refuses for every offset except 0 because the end overflows.
- Example: After fcntl (fd, F_LCK_MANDATORY, 1), F_SETLK with l_start 10 and l_len -5 locks bytes 15-19, expected 5-9. With l_start 10 and l_len 0, it fails with EACCES; expected: it locks everything from byte 10 on. lockf (fd, F_LOCK, 0) at any position but 0 fails in the same way.
- Fix: Add l_len to the offset if it is negative, and use INT64_MAX minus the offset as the length if it is 0.
- Run: `./run flock/mandatory.c`
- Printed:

		BUG l_start 10, l_len -5: 0, locked ...............LLLLL, expected .....LLLLL.......... and BUG l_start 10, l_len 0: -1, errno 13 (Permission denied), locked ...................., expected 0, ..........LLLLLLLLLL

## Mandatory locks fail with EBUSY instead of EAGAIN if somebody else has the lock

- Line 2161, medium, ran on Windows.
- Problem: If another process has locked the range, NtLockFile() returns STATUS_LOCK_NOT_GRANTED, which mand_lock() translates to EBUSY. Programs expect EAGAIN or EACCES from F_SETLK, and EWOULDBLOCK from flock(). flock() only converts EAGAIN and EACCES, so it returns EBUSY, too.
- Example: With F_LCK_MANDATORY on two descriptors of a file, one locks it. On the other one, fcntl (F_SETLK) and flock (LOCK_EX | LOCK_NB) return -1 with errno EBUSY; expected: EAGAIN or EACCES, and EWOULDBLOCK.
- Fix: In mand_lock(), set errno to EAGAIN if the status is STATUS_LOCK_NOT_GRANTED, before the general translation.
- Run: `./run flock/mandatory.c`
- Printed:

		BUG F_SETLK of what another one has locked: -1, errno 16 (Device or resource busy), expected -1, EAGAIN or EACCES

## lockf (F_TEST) ignores mandatory locks and always reports the range as free

- Line 1941, low, ran on Windows.
- Problem: F_TEST always calls lock(), which only knows advisory locks, even if the descriptor was switched to mandatory locks. The other functions of lockf() call mand_lock() in that case.
- Example: With F_LCK_MANDATORY on two descriptors, one locks bytes 5-9. At position 5 of the other one, lockf (fd, F_TEST, 5) returns 0; expected -1 with EAGAIN or EACCES, as F_TLOCK would fail.
- Fix: Call mand_lock (F_GETLK, &fl) there if mandatory_locking() is set, as for the other functions.
- Run: `./run flock/mandatory.c`
- Printed:

		BUG lockf (F_TEST) of what another one has locked: 0, errno 0 (No error), expected -1, EAGAIN or EACCES

## close() doesn't release a flock() lock on a terminal

- Line 409, low, ran on Windows.
- Problem: All descriptors of a terminal in a process share an archetype. While another one is open, fhandler_base::close_with_arch() in fhandler/base.cc returns before cleanup(), so del_my_locks() isn't called. As each open() has its own ID, closing the last descriptor later doesn't remove the lock either, and it stays until the process ends.
- Example: A process that has /dev/pty0 open opens it again, calls flock (fd, LOCK_EX) and close (fd). Another process's flock (LOCK_EX | LOCK_NB) on /dev/pty0 still fails; on Linux it succeeds.
- Fix: In fhandler_base::close_with_arch() in fhandler/base.cc, call del_my_locks (on_close) also before returning early because the archetype is still in use.
- Also in: fhandler/base.cc
- Run: `./run flock/tty.c`
- Printed:

		BUG flock() on /dev/pty0: locked before close(): 1, after: 1, expected 1 and 0

## The end of any child releases its parent's fcntl() lock on a terminal

- Line 368, low, ran on Windows.
- Problem: After fork(), del_my_locks (after_fork) removes the parent's POSIX locks from the child's list without signalling them. fhandler_pty_slave::fixup_after_fork() in fhandler/pty.cc doesn't call the base function that does this. So the child keeps the parent's lock in its list, and releases it for everybody when it closes the terminal or ends.
- Example: A process locks /dev/pty0 with fcntl (F_SETLK), and forks a child that only calls `_exit` (0). After that, another process can lock the terminal; on Linux the parent keeps its lock.
- Fix: In fhandler_pty_slave::fixup_after_fork() in fhandler/pty.cc, call del_my_locks (after_fork) if the descriptor has an ID, but not when fixup_after_exec() calls it.
- Also in: fhandler/pty.cc
- Run: `./run flock/ttychild.c`
- Printed:

		BUG /dev/pty0: locked before fork(): 1, after the child's end: 0, expected 1 and 1

## fcntl (F_SETLKW) uses a whole CPU while it waits for some OFD locks

- Line 1326, low, ran on Windows.
- Problem: Whoever waits for a POSIX lock also waits for the process that created the blocking lock, and uses a timeout of 0 if that process no longer exists. But if the blocking lock is an OFD lock, its creator can be gone while a child or a program started with exec() still has the lock. Then the loop runs without a pause, and keeps taking the file's mutex.
- Example: A process takes an OFD lock, forks, and ends; the child keeps the file open for 3 s. fcntl (F_SETLKW) in another process uses 2.97 s of CPU time until it gets the lock; expected almost none.
- Fix: Only open the process if the blocking lock is a POSIX lock, not if the wanted one is; remember block->lf_flags together with block->lf_wid before the mutex is released. Otherwise use the timeout of 100 ms.
- Run: `./run flock/cpu.c`
- Printed:

		BUG fcntl (F_SETLKW) returned 0 after about 3 s, and used 2.97 s of CPU time, expected almost none

## fcntl() leaks memory each time it fails with EDEADLK or ENOLCK

- Line 1289, low, ran on Windows.
- Problem: When lf_setlock() returns EDEADLK or ENOLCK, it doesn't put the new lockf_t into the list that the caller frees, as it does for EAGAIN and EINTR. So each such failure loses a block of 96 bytes in the cygheap, which fork() also copies to all children.
- Example: 100000 calls of F_OFD_SETLKW that fail with EDEADLK (also see the bug about EDEADLK without a deadlock) let the cygheap grow by 8.3 MB; expected 0.
- Fix: Before each return of EDEADLK or ENOLCK in lf_setlock() where the lock isn't linked yet, add it to the clean list: lock->lf_next = `*clean`; `*clean` = lock.
- Run: `T=100 ./run flock/leak.c`
- Printed:

		BUG 100000 calls failed with EDEADLK, Cygwin's heap grew by 8323072 bytes, expected 0

## What else was checked

I read all of flock.cc and its callers (close, dup, fork, spawn, exec, fcntl), and ran a program on Windows for every bug above; the programs that Linux can run print ok there. Some suspicions turned out to be wrong: random locks near the limit of 910 per file (ENOLCK changes nothing), leaks of handles, signals during mandatory F_SETLKW, locks on directories, /dev/null, FIFOs, pipes and sockets, and locks after SIGKILL or SIGTERM, which Cygwin releases properly. The fix for the exec() race was clearly confirmed with a changed DLL (0 of 150 rounds instead of 6 of 153), while for the stale inode number the numbers are smaller (0 of 3156 instead of 4 of 3210). I did not settle whether blocking mandatory locks can signal an already closed event handle after a signal (the event is closed before the helper thread ends), because I couldn't show any effect.
