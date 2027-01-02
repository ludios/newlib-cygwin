# Bugs found in winsup/cygwin/fhandler/mqueue.cc

[README.md](../README.md) explains this.

## mq_send() signals the mq_notify() owner before the message is queued, which can deadlock the queue

- Line 857, high, ran on Windows.
- Problem: mq_timedsend() calls sigqueue() while it holds the queue's mutex and before it inserts the message. If a process sends to a queue on which it is registered itself, the signal handler runs inside that sigqueue() call. mq_receive() in the handler then finds an empty queue: it fails with EAGAIN, or, without O_NONBLOCK, waits forever with the mutex still locked, so that every other user of the queue hangs, too.
- Example: mq_notify(m, SIGEV_SIGNAL/SIGUSR1) with a handler that calls mq_receive(m), then mq_send(m, "hello", 5, 0) in the same thread. Actual: mq_receive() in the handler returns EAGAIN, or hangs on a blocking queue. Expected (Linux): it returns 5.
- Fix: When inserting into an empty queue, only copy mqh_event and mqh_pid and clear mqh_pid. Call sigqueue() after the message is in the list and the mutex is released.
- Run: `./run fhandler-mqueue/selfsend.c`
- Printed:

		BUG: blocking queue: mq_receive() in the handler of the notification hangs, expected 5 (and: BUG: meanwhile, mq_getattr() in another process hangs)

## After mq_receive() times out or is interrupted once, mq_notify() never notifies again

- Line 971, high, ran on Windows.
- Problem: mq_timedrecv() increments mqh_nwait before it waits, but only decrements it if the wait succeeds. After a timeout, EINTR, an invalid time limit, pthread_cancel() or a killed process, the counter in the queue's file stays above 0. mq_timedsend() only notifies if it is 0, so nobody gets a notification from this queue anymore, until it is removed.
- Example: mq_timedreceive() on an empty queue fails with ETIMEDOUT; then mq_notify(SIGUSR1) returns 0, and mq_send() puts a message into the empty queue. Actual: no signal, also with a new descriptor. Expected: one SIGUSR1.
- Fix: Change mqh_nwait with InterlockedIncrement() and InterlockedDecrement(), and also decrement it when cond_timedwait() fails (the mutex isn't held then) and before the thread is cancelled.
- Run: `./run fhandler-mqueue/nwait.c`
- Printed:

		BUG: after a timeout, mq_notify() returned 0, then 0 signal(s) came, expected 1

## mq_send() that waited for a full queue sends no notification when the queue has become empty

- Line 855, high, ran on Windows.
- Problem: mq_timedsend() checks for an empty queue, and so for the notification, only before it waits for room. If the receiver empties the queue before the waiting sender continues, the message arrives in an empty queue, but nobody gets the signal. A consumer that registers first and then reads until EAGAIN, as the manual page recommends, then waits forever for its signal.
- Example: The queue is full (mq_maxmsg 10), another process waits in mq_send(). The receiver calls mq_notify(), then mq_receive() with O_NONBLOCK until EAGAIN. Actual: 10 messages, then the 11th is in the queue without a signal. Expected (Linux): it gets all 11, or a signal.
- Fix: Check mqh_pid after the wait, where the message is inserted and mq_curmsgs is still 0 (line 919), instead of before it.
- Run: `./run fhandler-mqueue/lostnotify.c`
- Printed:

		BUG: mq_maxmsg 10: 45 of 50 messages came into the empty queue without a signal, expected 0

## dup() of a queue descriptor and close() of both free the buffer twice, corrupting the DLL's heap

- Line 542, high, ran on Windows.
- Problem: dup() first clones the fhandler, and fhandler_mqueue::copy_from() copies the pointer filebuf. fhandler_mqueue::dup() then copies the contents onto itself instead of allocating a new buffer. Both destructors free the same block, so cygheap later hands out one block for several things.
- Example: Three times close(dup(m)), then close(m), then open some ordinary files. Actual: open() fails with EFAULT and the process hangs. Expected: all opens succeed.
- Fix: In fhandler_mqueue::dup(), allocate a new buffer for the child (cmalloc_abort (HEAP_BUF, FILESIZE)) before the memcpy(), as fhandler_virtual::dup() does. Also reset the pointer if fhandler_disk_file::dup() fails.
- Run: `./run fhandler-mqueue/dupfree.c`
- Printed:

		open ("/tmp/dupfree2"): Bad address / BUG: after 3 times dup() and close(), a process that opens 8 files ended with status -1 (-1: hung), expected 0

## A queue descriptor made with dup() is unusable after fork() or exec()

- Line 549, high, ran on Windows.
- Problem: dup() clears close-on-exec, and dtable::fixup_after_fork() only calls fixup_after_fork() if close-on-exec or need_fork_fixup is set, which a queue never sets. There is no fixup_after_exec() either. So the child has the parent's handle values and mapping address, which mean nothing or something else there: calls fail or wait forever on a foreign handle, and close() closes foreign handles.
- Example: d = dup(m); fork(); read(d) or mq_getattr(d) in the child. Actual: it hangs or fails with EBADF. Or `cat < /dev/mqueue/NAME` in bash: it prints nothing, while `cat /dev/mqueue/NAME` prints the QSIZE line. Linux: both work.
- Fix: Call need_fork_fixup (true) in mq_open(). Override set_close_on_exec() so that the section, mutex and event handles become inheritable, and add a fixup_after_exec() that maps the section again (Tried.)
- Run: `T=60 ./run fhandler-mqueue/dupexec.c`
- Printed:

		BUG: read() after dup() and fork(): hangs, expected success / BUG: mq_getattr() after dup() and exec(): fails, expected success

## Each mq_open() and mq_close() leaks a file handle

- Line 562, medium, ran on Windows.
- Problem: mq_open_finish() opens the file's default stream and stores it as the io_handle. fhandler_mqueue::close() closes the section, the events and the mutex, but never io_handle, and doesn't call the base class. So the handle stays open until the process ends, and it keeps the file open.
- Example: 200 times mq_close(mq_open("/leak", O_RDWR)). Actual: 200 more open handles in the process. Expected: none.
- Fix: End fhandler_mqueue::close() with `return fhandler_disk_file::close (flag);`. fhandler_base::close() already handles nohandle().
- Run: `./run fhandler-mqueue/leak.c`
- Printed:

		BUG: 200 more open handles after 200 times mq_open() and mq_close(), expected about 0

## mq_open() overflows a stack buffer if the queue's name is longer than 244 bytes

- Line 161, medium, ran on Windows.
- Problem: buf has NAME_MAX + 11 WCHARs, but gets "mqueue/mtx" plus get_name(), which begins with "/dev/mqueue/". Names of 245 to 255 bytes, which check_path() allows, write up to 22 bytes behind it. From 253 bytes on, mq_open() fails with EFAULT, leaves the new file behind and its exclusive handle open, so the next mq_open() of that name waits forever.
- Example: mq_open() with a name of '/' and 254 letters, O_CREAT|O_RDWR. Actual: -1, EFAULT. Expected (Linux): success.
- Fix: Make buf MQ_LEN WCHARs longer: WCHAR buf[MQ_LEN + NAME_MAX + sizeof ("mqueue/XXX")].
- Run: `./run fhandler-mqueue/longname.c`
- Printed:

		BUG: name of 255 bytes: mq_open: Bad address, expected success

## close(), exec() and exit don't undo mq_notify(), so wrong programs get the signal

- Line 562, medium, ran on Windows.
- Problem: Only mq_close() removes the registration; close(), exec() and the end of the process leave the pid in the queue's file, even over a restart of Windows. The next message sends the signal to whatever program has that pid then, which usually kills it. Other processes get EBUSY from mq_notify() as long as a process or zombie with that pid exists.
- Example: A child calls mq_notify(SIGUSR1), then execs `sleep 2`; then a message arrives. Actual: SIGUSR1 kills sleep. Expected (Linux): nothing happens to it. The same with close(m), then mq_notify(m2): EBUSY instead of success.
- Fix: In fhandler_mqueue::close(), before unmapping, lock the mutex and set mqh_pid to 0 if it is myself->pid, as Linux does at each close. The mq_notify() call in mq_close() is then unnecessary.
- Run: `./run fhandler-mqueue/noclose.c`
- Printed:

		BUG: after exec(), a message arrived: sleep ended with status 30, expected 0 (signal 30 is SIGUSR1). stalepid.c shows the same with an unrelated process in a later Cygwin session: BUG: an unrelated process with pid 1409 ended with status 30, expected 0

## mq_send() works on O_RDONLY queues, mq_receive() on O_WRONLY queues

- Line 835, medium, ran on Windows.
- Problem: mq_timedsend() and mq_timedrecv() never look at the access mode with which the descriptor was opened. A reader can add messages, and a writer can take messages away from the real reader.
- Example: mq_send(mq_open("/q", O_RDONLY), "x", 1, 0). Actual: 0, the message is sent. Expected (POSIX, Linux): -1, EBADF.
- Fix: Fail with EBADF in mq_timedsend() if (get_flags () & O_ACCMODE) == O_RDONLY, and in mq_timedrecv() if it is O_WRONLY.
- Run: `./run fhandler-mqueue/access.c`
- Printed:

		BUG: mq_receive() with O_WRONLY: 1, No error, expected -1, EBADF

## `mq_*()` functions with a bad pointer leave the queue's mutex locked; mq_receive() also damages the queue

- Line 724, medium, ran on Windows.
- Problem: The functions touch the program's memory while they hold the mutex. After a fault, mq_getattr(), mq_setattr() and mq_notify() don't unlock it, and in mq_send() and mq_receive() `if (mutex_locked)` isn't true after a fault either, so all other processes hang until that thread ends. mq_receive() has already removed the message from the list, but not from mq_curmsgs, so the next receiver dies in api_fatal(). errno is EBADF instead of EFAULT.
- Example: mq_setattr(m, NULL, &old), which succeeds on Linux, or any call with an invalid pointer; then another process calls mq_send(). Actual: it hangs. Expected: the first call succeeds or fails with EFAULT, and the queue stays usable. badrecv.c shows the damaged queue.
- Fix: Copy arguments before locking and results after unlocking where possible. In send and receive, make mutex_locked volatile and copy the message before changing the list; use EFAULT in the `__except` clauses. Let mq_setattr() accept NULL.
- Run: `T=60 ./run fhandler-mqueue/badptr.c`
- Printed:

		BUG: after mq_setattr() with a bad pointer, another process that uses the queue hangs, expected success; badrecv.c: *** fatal error - mq_receive: curmsgs = 1; head = 0

## A signal during contention makes mq_send() and mq_receive() fail with EPERM

- Line 589, medium, ran on Windows.
- Problem: If a signal arrives while mutex_lock() waits for the queue's mutex, it sets errno to EINTR and returns 1. The callers then do `errno = n`, which turns it into 1, EPERM. This also happens with SA_RESTART handlers and O_NONBLOCK queues, where Linux never fails for that reason.
- Example: Several processes send and receive messages of 1 MB in one queue, and one of them has an interval timer with an SA_RESTART handler. Actual: some calls fail with "Operation not permitted". Expected: no failure, or at most EINTR without SA_RESTART.
- Fix: Call mutex_lock() with eintr = false in mq_timedsend(), mq_timedrecv() and fill_filebuf(), because the mutex is only held for a short time, and return EINTR instead of 1.
- Run: `T=60 ./run fhandler-mqueue/eperm.c`
- Printed:

		BUG: 11859 rounds of mq_send() and mq_receive(), 325 failed with EPERM, expected 0

## After fork(), fstat() and fchmod() of a queue in the child use a stale handle

- Line 551, medium, ran on Windows.
- Problem: fixup_after_fork() duplicates the section, events and mutex, but not io_handle, the handle of the file, which isn't inheritable. In the child it has the parent's value, which belongs to nothing or to another object of the child.
- Example: m = mq_open(...); fork(); in the child: fstat(m) and fchmod(m, 0777). Actual: fstat() reports mode 0100000, fchmod() fails with EBADF. Expected: mode 0100600 and success.
- Fix: Call fhandler_disk_file::fixup_after_fork (parent) at the beginning of fhandler_mqueue::fixup_after_fork().
- Run: `./run fhandler-mqueue/forkstat.c`
- Printed:

		BUG: child: fstat() = 0, mode 100000, expected 0, mode 100600 / BUG: child: fchmod() = -1, Bad file descriptor, expected 0

## mq_notify() accepts SIGEV_THREAD, but never calls the function

- Line 807, medium, ran on Windows.
- Problem: mq_notify() stores any struct sigevent and returns 0, but mq_timedsend() only acts on SIGEV_SIGNAL. So a program with SIGEV_THREAD waits forever. Invalid values of sigev_notify and sigev_signo are accepted, too, while Linux returns EINVAL.
- Example: mq_notify() with SIGEV_THREAD and a function, then mq_send(). Actual: mq_notify() returns 0, the function is never called. Expected: a call in a new thread. mq_notify() with sigev_signo 12345: 0 instead of EINVAL.
- Fix: Check sigev_notify and sigev_signo in mq_notify(), and fail with EINVAL for what isn't supported, at least until SIGEV_THREAD is implemented.
- Run: `./run fhandler-mqueue/sigevthread.c`
- Printed:

		BUG: mq_notify() with SIGEV_THREAD: 0, No error, the function was not called, expected a call

## Queues of more than 2 GB can be created, but their message links overflow

- Line 271, medium, ran on Windows.
- Problem: mq_open() allows 32768 messages of 1 MB each, i.e. 32 GB. But msg_next, mqh_head and mqh_free are int32_t offsets, and nothing checks the size. Messages beyond 2 GB get negative offsets, so mq_send() accesses memory in front of the mapping: it fails with EBADF, or overwrites whatever is there.
- Example: mq_open() with mq_maxmsg 2100 and mq_msgsize 1048576, then 2100 times mq_send() of 1 byte. Actual: EBADF after 2048 messages. Expected: 2100 messages, or an error from mq_open().
- Fix: Let mqinfo_create() fail with ENOSPC if filesize is larger than INT32_MAX, before it changes the file's size.
- Run: `T=60 ./run fhandler-mqueue/overflow.c`
- Printed:

		BUG: sent 2048 messages of 1 byte, then: Bad file descriptor, expected 2100

## After fchmod() on a newly created queue, fstat() says that it is a directory

- Line 146, low, ran on Windows.
- Problem: When mq_open() creates the file, the attributes in pc stay INVALID_FILE_ATTRIBUTES (0xffffffff), because the file didn't exist before. fchmod() clears the read-only bit in them, so that the value looks valid, with the directory bit set. fhandler_base::open() has a comment about exactly this problem and refreshes the attributes, mq_open() doesn't.
- Example: m = mq_open("/q", O_CREAT|O_RDWR, 0600, &a); fchmod(m, 0666); fstat(m, &s). Actual: st_mode is 040666, S_ISDIR. Expected: 0100666.
- Fix: If created, call pc.get_finfo (get_handle ()) and pc.file_attributes (pc.fai ()->BasicInformation.FileAttributes) at the end of mq_open() (Tried.)
- Run: `./run fhandler-mqueue/chmodnew.c`
- Printed:

		BUG: fchmod() = 0, then fstat(): mode 40666, S_ISREG 0, S_ISDIR 1, expected mode 100666

## open() of a file in /dev/mqueue fails with EINVAL with O_NOFOLLOW, O_APPEND, O_NOATIME or O_SYNC

- Line 55, low, ran on Windows.
- Problem: fhandler_mqueue::open() only removes four flags before it calls mq_open(), which refuses all flags that it doesn't know. So ordinary programs that use e.g. O_NOFOLLOW can't read these files, although reading them is supported.
- Example: `grep -r QSIZE /dev/mqueue` prints "/dev/mqueue/q1: Invalid argument", and tar fails the same way. Expected (Linux): open() succeeds.
- Fix: In fhandler_mqueue::open(), only pass on the flags that mq_open() knows: flags &= O_ACCMODE | O_CLOEXEC | O_CREAT | O_EXCL | O_NONBLOCK. Handle O_DIRECTORY (ENOTDIR) before that.
- Run: `./run fhandler-mqueue/flags.c`
- Printed:

		BUG: open() with O_NOFOLLOW: -1, Invalid argument, expected success

## lseek() on a queue accepts negative positions, and read() then returns other memory

- Line 466, low, ran on Windows.
- Problem: lseek() stores any position without a check. With a negative one, read() copies from before filebuf, i.e. from unrelated memory in the DLL's heap.
- Example: fd = open("/dev/mqueue/q", O_RDONLY); lseek(fd, -30, SEEK_SET); read(fd, b, 30). Actual: lseek() returns -30, read() returns 30 foreign bytes. Expected: lseek() fails with EINVAL.
- Fix: Compute the new position in a local variable, and fail with EINVAL without changing `position` if it is negative.
- Also in: fhandler/virtual.cc
- Run: `./run fhandler-mqueue/lseekneg.c`
- Printed:

		BUG: /dev/mqueue/lseekneg: lseek (-30) = -30, No error, expected -1, EINVAL; read() = 30, bytes: 00 00 00 00 00 00 a0 39 02 00 08 00 ...

## The signal of mq_notify() has si_code SI_QUEUE instead of SI_MESGQ

- Line 861, low, ran on Windows.
- Problem: mq_timedsend() uses sigqueue() to notify, which always sets si_code to SI_QUEUE. POSIX and Linux say SI_MESGQ, which Cygwin's signal.h defines, too. A handler that checks si_code ignores the notification.
- Example: mq_notify() with SIGEV_SIGNAL and an SA_SIGINFO handler, then mq_send(). Actual: si_code is 5 (SI_QUEUE). Expected: 3 (SI_MESGQ).
- Fix: Fill a siginfo_t with si_code = SI_MESGQ and the value, and call sig_send() with it instead of sigqueue().
- Run: `./run fhandler-mqueue/sicode.c`
- Printed:

		BUG: si_code 5, expected 3 (SI_MESGQ), SI_QUEUE is 5

## mq_timedreceive() and mq_timedsend() time out at once if tv_sec is very large

- Line 631, low, ran on Windows.
- Problem: timespec_to_filetime() in times.cc multiplies tv_sec by 10000000 without a check for overflow. So a time limit such as LONG_MAX, meant as "never", becomes a time in 1970. The fix belongs into times.cc; thread.cc has its own copy of the calculation with the same fault.
- Example: mq_timedreceive() on an empty queue with abstime = { LONG_MAX, 0 }. Actual: ETIMEDOUT at once. Expected (Linux): it waits.
- Fix: Limit tv_sec to (INT64_MAX - FACTOR) / NS100PERSEC - 1 in timespec_to_filetime() and in pthread_convert_abstime().
- Also in: times.cc, thread.cc
- Run: `./run fhandler-mqueue/longmax.c`
- Printed:

		BUG: mq_timedreceive() until LONG_MAX: -1, Connection timed out, expected EINTR after 2 s

## mq_open("/.", O_CREAT) treats a directory's fhandler as a queue and writes past its end

- Line 60, low, ran on Windows. The list has it at winsup/cygwin/posix_ipc.cc:202, because [that file](../posix_ipc/bugs.md) has the same bug.
- Problem: The cause is mq_open() in posix_ipc.cc: it casts what build_fh_name() returns to fhandler_mqueue without checking. For "/." and "/.." that is the smaller object of a directory, so fhandler_mqueue::mq_open() writes behind it in the DLL's heap. It also adds a stream :mqueue to the directory and returns a descriptor that no mq function accepts.
- Example: mq_open("/.", O_CREAT|O_RDWR, 0600, NULL). Actual: it returns 3, and mq_send(3) fails with EBADF. Expected (Linux): -1, EACCES.
- Fix: In mq_open() in posix_ipc.cc, fail with EACCES if !fh->is_mqueue (), but keep the errno of a path error. Or refuse "." and ".." in check_path().
- Run: `./run fhandler-mqueue/dot.c`
- Printed:

		BUG: mq_open ("/.", O_CREAT): 3, No error, expected -1, EACCES. (That it writes past the end follows from the sizes: fhandler_mqueue has 576 bytes, 96 more than fhandler_disk_file.)

## What else was checked

I read the whole file with its callers in posix_ipc.cc and dtable.cc, ran every reported bug on Windows with the unchanged DLL, and ran most programs on Linux, where they print ok (not overflow.c and eperm.c). A trial DLL with fixes cured the first 15 bugs, except that I didn't implement SIGEV_THREAD. These suspicions were wrong or not worth reporting: lost wakeups with several senders and receivers (a stress test passed), races between processes that create the same queue (only rare EACCES while it is being deleted), umask, and fcntl() without F_SETFL and F_SETFD, which is on purpose. I left out that poll() always reports a queue as ready, as a missing feature, and I could not show in practice that the stale handle after fork() hits another file, or that mq_open("/.") crashes something.
