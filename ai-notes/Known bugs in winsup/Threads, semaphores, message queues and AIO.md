# Threads, semaphores, message queues and AIO

[Known bugs in winsup](../Known%20bugs%20in%20winsup.md) explains this list.

## winsup/cygwin/thread.cc

[Programs and details](../../prime/bugs/thread/bugs.md)

- 1848 (high): pthread_mutex_timedlock() timing out during an unlock lets two threads own the mutex. Fix: After a timeout, give up only with a compare-and-exchange from n to n - 1 while lock_counter > 1. If it is 1, the owner has already unlocked the mutex for this thread, so wait for the event and take the mutex. (Tried in a changed DLL: no failure in 1258 rounds.) Also reported for libc/mtx.c:87. [timedlock.c]
- 2444 (high): Two threads' first use of a PTHREAD_RWLOCK_INITIALIZER lock creates two locks. Fix: When called for a static initializer, check is_initializer (rwlock) again after taking rwlock_initialization_lock, and do nothing if it isn't one anymore. (Tried in a changed DLL: 0 of 5000.) [rwinit.c]
- 2885 (high): sem_timedwait() returns the error number instead of -1 and doesn't set errno. Fix: In semaphore::clockwait(), replace `return err` by set_errno (err) and return -1, and do the same with EINVAL after the `__except`. (The first part was tried in a changed DLL and works.) [semtimed.c]
- 2151 (high): fork() hangs while another thread waits for input in fgets() or getchar(). Fix: In `__fp_lock()` of newlib/libc/stdio/findfp.c, use `_ftrylockfile()` and go on without the streams that are in use; the child resets all mutexes anyway, and unlocking a stream that wasn't locked only returns EPERM. (Not tried.) [forkstdin.c]
- 561 (high): Process crashes and loses buffered output if the last thread to end is detached. Fix: Delete the object only after the decrement of threadcount has shown that other threads remain, and then set `_my_tls.tid` to the null pthread. (Tried.) [detachexit.c]
- 2559 (high): Child of fork() dies if another thread calls sem_init() meanwhile. Fix: Initialize currentvalue with value instead of -1 in the constructor for unnamed semaphores. (Tried in a changed DLL: no child failed.) [forksem.c]
- 1541 (high): Readers stay blocked after a waiting pthread_rwlock_timedwrlock() has timed out. Fix: Call release() before leaving wrlock() with ETIMEDOUT. (Tried.) [rwtimeout.c]
- 1067 (medium): Cleanup handler can run twice, and blocks pthread_cancel(), pthread_detach() and joining. Fix: Take the handler off cleanup_stack first, and call it without the thread's mutex. Only the thread itself uses that stack, so it needs no lock. (Tried in a changed DLL, both programs work.) [cleanuptwice.c]
- 511 (medium): pthread_create() always fails with EAGAIN if the guard size is 0. Fix: In create_posix_thread(), skip the VirtualAlloc() of the guard pages if real_guardsize is 0. (Tried.) [guard0.c]
- 1770 (medium): Destructors of thread-specific data aren't called again for values that destructors set. Fix: Set the flag whenever a destructor was called, and make it a variable of the thread, e.g. in `_my_tls.locals`. (Tried.) [keydtor.c]
- 1732 (medium): pthread_key_delete() hangs in a destructor of the key, and in a forked child. Fix: In run_destructor(), copy the function pointer and the value, drop busy_cnt while the destructor runs, and don't touch the key object afterwards. (Tried in a changed DLL, both programs work.) [keydelete.c]
- 3110 (medium): Cancelling a thread in pthread_barrier_wait() blocks all other threads forever. Fix: Disable cancellation with pthread_setcancelstate() around the loop with pthread_cond_wait(), and restore the old state afterwards. (Tried.) [barriercancel.c]
- 2120 (medium): pthread_once() hangs forever after its function was cancelled; exceptions end the process. Fix: Push a cleanup handler around init_routine() that unlocks the mutex and decrements the state. (Tried in a changed DLL, works for cancellation.) Exceptions also need an export that the unwinder can pass, as the NOSIGFE function qsort() has, and the same cleanup during unwinding. [oncecancel.c]
- 1462 (medium): pthread_rwlock_clockrdlock() with CLOCK_MONOTONIC times out much too early. Fix: Before the next wait in rdlock() and wrlock(), make a relative timeout negative again, or compute it anew in each round as `__pthread_cond_clockwait()` does. (The first was tried in a changed DLL, works.) [rwclock.c]
- 2170 (medium): The child of `_Fork()` can't wait reliably, as its thread objects aren't repaired. Fix: Call the atfork functions for `_Fork()`, too (lock_pthread in local_includes/sigproc.h, dofork() in fork.cc), with an argument that makes them skip only the program's handlers. (Tried in a changed DLL: 0 of 20.) [`_fork.c`]
- 4134 (medium): pthread_cond_destroy() and pthread_barrier_destroy() fail with EBUSY after all threads were woken. Fix: Let pthread_cond_destroy() wait until the woken threads have left, i.e. while waiting != 0 and waiting == pending, and return EBUSY only if others wait. pthread_barrier::destroy() must also wait until nobody uses its mutex. [conddestroy.c]
- 2661 (medium): sem_wait() fails with EINTR although the signal handler has SA_RESTART. Fix: Use cw_sig instead of cw_sig_eintr. Then cygwait() calls the handler and only returns WAIT_SIGNALED if it has no SA_RESTART. (Not tried.) [semrestart.c]
- 4195 (medium): pthread_cond_timedwait() with a time that has passed never releases the mutex. Fix: If pthread_convert_abstime() says ETIMEDOUT in the first round, call wait() once with a timeout of 0, which releases the mutex and also takes a signal that is already there. [pasttime.c]
- 1933 (medium): fork() after pthread_spin_init() with PTHREAD_PROCESS_SHARED kills every child. Fix: Return EINVAL for PTHREAD_PROCESS_SHARED in pthread_spinlock::init(), as pthread_mutexattr_setpshared() does, because such a lock can't work between processes here. (Tried.) [spinshared.c]
- 3373 (medium): pthread_sigqueue() doesn't check the signal number: it hangs or ends the process. Fix: Handle the number as pthread_kill() does: EINVAL outside 0 to `_NSIG` - 1, 0 for signal 0, and get_errno() if sig_send() returns -1. [sigq.c]
- 3786 (medium): pthread_getattr_np() crashes for a thread that has ended but wasn't joined. Fix: Only look at the TEB if the thread still runs, and inside `__try`, because it can end at any moment. Otherwise use thread->attr.stackaddr and stacksize, as if the query had failed. [getattr.c]
- 1018 (medium): Enabling asynchronous cancellation doesn't act on a cancellation that is already pending. Fix: Call testcancel() at the end of setcancelstate() and setcanceltype() if canceltype is PTHREAD_CANCEL_ASYNCHRONOUS. (Tried.) [asyncpending.c]
- 1455 (medium): pthread_rwlock_rdlock() by the thread with the write lock hangs instead of returning EDEADLK. Fix: Return EDEADLK in rdlock() if writer == pthread::self(). (Tried.) [rwself.c]
- 2385 (medium): Timeouts with a huge tv_sec end at once, and a negative tv_sec gives EINVAL. Fix: Limit tv_sec to the largest value that fits (about 9e11) before the multiplication, and check only tv_nsec for validity. Also reported for libc/mtx.c:87. [farfuture.c]
- 508 (low): pthread_create() truncates stack sizes of 4 GB and more to 32 bits. Fix: Use size_t for stacksize in pthread::create() and for stacksize and real_stacksize in create_posix_thread(). (Tried.) [bigstack.c]
- 1701 (low): pthread_key_create() succeeds beyond PTHREAD_KEYS_MAX with keys that only half work. Fix: If the loop in the constructor finds no free slot, call TlsFree() and set magic to 0, so that pthread_key_create() returns EAGAIN. (Tried.) [keylimit.c]
- 229 (low): pthread_cond_wait() with an unlocked error-checking mutex waits instead of returning EPERM. Fix: In can_be_unlocked(), accept no_owner() only if type isn't PTHREAD_MUTEX_ERRORCHECK. [condcheck.c]
- 2369 (low): pthread_cond_clockwait() and similar functions accept clocks that don't exist. Fix: Return EINVAL in pthread_convert_abstime() if clock_gettime() fails or if the clock is one for CPU time. [badclock.c]
- 2865 (low): sem_timedwait() ignores a pending cancellation if it doesn't have to wait. Fix: Call pthread_testcancel() at the beginning of semaphore::clockwait(). (Tried.) [semcancel.c]
- 1936 (low): A mutex that the forking thread has locked is unlocked in the child. Fix: In `_fixup_after_fork()`, if the mutex is locked and its owner is pthread::self(), keep recursion_counter and set lock_counter to 1. [forkmutex.c]
- 1495 (low): pthread_rwlock_tryrdlock() fails for a reader that could lock again, if a writer waits. Fix: Call lookup_reader() first in tryrdlock(), and return EBUSY only if the thread isn't a reader yet. (Tried.) [tryrd.c]
- 1136 (low): The name given with pthread_setname_np() is never freed when the thread ends. Fix: Call free (name) in ~pthread_attr(); only pthread_setname_np() ever sets name. [setname.c]
- 3238 (low): pthread_setname_np() accepts a name of 16 characters, which is then cut off. Fix: Compare with strlen (name) >= THRNAMELEN. [setname.c]
- 3341 (low): pthread_kill() returns ESRCH for an ended thread that wasn't joined yet. Fix: Return 0 instead of ESRCH if the thread object is valid but the thread has ended. [killended.c]
- 2276 (low): pthread_getattr_np() calls a thread detached while another one waits in pthread_join(). Fix: In pthread_getattr_np(), report PTHREAD_CREATE_JOINABLE if thread->joiner is set and isn't the thread itself. [joinattr.c]
- 4549 (low): pthread_barrier_init() leaks the barrier object if it fails. Fix: If init() returns an error, call delete_and_clear (bar) before returning it. [barrierinit.c]
- Listed elsewhere: 2774 (posix_ipc.cc:473, semthreads.c).

## winsup/cygwin/libc/mtx.c

[Programs and details](../../prime/bugs/libc-mtx/bugs.md)

- 65 (medium): mtx_init() leaks its mutex attribute object, 32 bytes per call. Fix: Call pthread_mutexattr_destroy(&attr) after pthread_mutex_init(), also if settype or init failed. FreeBSD's current lib/libstdthreads/mtx.c does exactly this. [attrleak.c]
- 43 (low): mtx_destroy() of a mutex that is still locked silently leaks it and its handle. Fix: Maybe none, as C doesn't allow it. Don't unlock the mutex if pthread_mutex_destroy() returns EBUSY, because another thread may own it. [destroylocked.c]
- Listed elsewhere: 87 (thread.cc:1848, timedlock.c), 87 (thread.cc:2385, farfuture.c).

## winsup/cygwin/posix_ipc.cc

[Programs and details](../../prime/bugs/posix_ipc/bugs.md)

- 506 (high): exit() and sem_close() overwrite 24 bytes of an unrelated file after sem_open()'s descriptor is reused. Fix: Don't keep the file in the program's descriptor table: keep a private handle in the semaphore object. At least remember st_dev and st_ino, and in `_sem_close()` don't lock, write or close the descriptor if fstat() shows a different file. [fdreuse.c]
- 502 (high): sem_post() gets lost if several processes close a named semaphore at the same time. Fix: In `_sem_close()`, get only the descriptor first, take the lock, and then read the value with getinternal(). With a DLL changed like that, the program printed 0 lost of 2000 in three runs. [lostpost.c]
- 473 (high): sem_close() destroys a named semaphore that the process opened several times. Fix: Count the opens in class semaphore (thread.cc): semaphore::open() increments the counter while it holds the list's lock. sem_close() only writes the value, deletes the object and closes the descriptor when the counter reaches 0. Also reported for thread.cc:2774. [semthreads.c]
- 73 (medium): shm_open(), sem_open(), mq_open() and the unlink functions overflow the stack for an empty name. Fix: Also test for the empty name: if (!name || !name[0] || !strchr (`"/\\"`, name[0])) fail with EINVAL. [emptyname.c]
- 73 (medium): sem_open() and shm_open() reject names without a leading slash, and the longest names. Fix: Require the leading slash only for message queues; for the others, skip it if it is there. Compare the length without the slash. [names.c]
- 144 (medium): shm_open() fails with EINVAL if O_CLOEXEC, O_NOFOLLOW or O_NONBLOCK is given. Fix: Add O_CLOEXEC, O_NOFOLLOW and O_NONBLOCK to the allowed flags. [flags.c]
- 198 (medium): After mq_open() with an invalid attr pointer, all other threads hang in open() and close(). Fix: Copy `*attr` to a local struct mq_attr before cygheap_fdnew takes the lock, and pass the copy on. [mqattr.c]
- 202 (low): mq_open("/.") and mq_open("/..") treat a directory as a queue and change its permissions. Fix: After build_fh_name(), check fh->is_mqueue(), and if it is NULL, fail with EACCES and delete fh. Also reported for fhandler/mqueue.cc:60. [mqdot.c]
- 404 (low): sem_open() reads and writes its file in text mode, if that is the default. Fix: Add O_BINARY to both open() calls in sem_open(). [textmode.c]

## winsup/cygwin/fhandler/mqueue.cc

[Programs and details](../../prime/bugs/fhandler-mqueue/bugs.md)

- 857 (high): mq_send() signals the mq_notify() owner before the message is queued, which can deadlock the queue. Fix: When inserting into an empty queue, only copy mqh_event and mqh_pid and clear mqh_pid. Call sigqueue() after the message is in the list and the mutex is released. [selfsend.c]
- 971 (high): After mq_receive() times out or is interrupted once, mq_notify() never notifies again. Fix: Change mqh_nwait with InterlockedIncrement() and InterlockedDecrement(), and also decrement it when cond_timedwait() fails (the mutex isn't held then) and before the thread is cancelled. [nwait.c]
- 855 (high): mq_send() that waited for a full queue sends no notification when the queue has become empty. Fix: Check mqh_pid after the wait, where the message is inserted and mq_curmsgs is still 0 (line 919), instead of before it. [lostnotify.c]
- 542 (high): dup() of a queue descriptor and close() of both free the buffer twice, corrupting the DLL's heap. Fix: In fhandler_mqueue::dup(), allocate a new buffer for the child (cmalloc_abort (HEAP_BUF, FILESIZE)) before the memcpy(), as fhandler_virtual::dup() does. Also reset the pointer if fhandler_disk_file::dup() fails. [dupfree.c]
- 549 (high): A queue descriptor made with dup() is unusable after fork() or exec(). Fix: Call need_fork_fixup (true) in mq_open(). Override set_close_on_exec() so that the section, mutex and event handles become inheritable, and add a fixup_after_exec() that maps the section again (Tried.) [dupexec.c]
- 562 (medium): Each mq_open() and mq_close() leaks a file handle. Fix: End fhandler_mqueue::close() with `return fhandler_disk_file::close (flag);`. fhandler_base::close() already handles nohandle(). [leak.c]
- 161 (medium): mq_open() overflows a stack buffer if the queue's name is longer than 244 bytes. Fix: Make buf MQ_LEN WCHARs longer: WCHAR buf[MQ_LEN + NAME_MAX + sizeof ("mqueue/XXX")]. [longname.c]
- 562 (medium): close(), exec() and exit don't undo mq_notify(), so wrong programs get the signal. Fix: In fhandler_mqueue::close(), before unmapping, lock the mutex and set mqh_pid to 0 if it is myself->pid, as Linux does at each close. The mq_notify() call in mq_close() is then unnecessary. [noclose.c]
- 724 (medium): `mq_*()` functions with a bad pointer leave the queue's mutex locked; mq_receive() also damages the queue. Fix: Copy arguments before locking and results after unlocking where possible. In send and receive, make mutex_locked volatile and copy the message before changing the list; use EFAULT in the `__except` clauses. Let mq_setattr() accept NULL. [badptr.c]
- 589 (medium): A signal during contention makes mq_send() and mq_receive() fail with EPERM. Fix: Call mutex_lock() with eintr = false in mq_timedsend(), mq_timedrecv() and fill_filebuf(), because the mutex is only held for a short time, and return EINTR instead of 1. [eperm.c]
- 551 (medium): After fork(), fstat() and fchmod() of a queue in the child use a stale handle. Fix: Call fhandler_disk_file::fixup_after_fork (parent) at the beginning of fhandler_mqueue::fixup_after_fork(). [forkstat.c]
- 807 (medium): mq_notify() accepts SIGEV_THREAD, but never calls the function. Fix: Check sigev_notify and sigev_signo in mq_notify(), and fail with EINVAL for what isn't supported, at least until SIGEV_THREAD is implemented. [sigevthread.c]
- 271 (medium): Queues of more than 2 GB can be created, but their message links overflow. Fix: Let mqinfo_create() fail with ENOSPC if filesize is larger than INT32_MAX, before it changes the file's size. [overflow.c]
- 146 (low): After fchmod() on a newly created queue, fstat() says that it is a directory. Fix: If created, call pc.get_finfo (get_handle ()) and pc.file_attributes (pc.fai ()->BasicInformation.FileAttributes) at the end of mq_open() (Tried.) [chmodnew.c]
- 55 (low): open() of a file in /dev/mqueue fails with EINVAL with O_NOFOLLOW, O_APPEND, O_NOATIME or O_SYNC. Fix: In fhandler_mqueue::open(), only pass on the flags that mq_open() knows: flags &= O_ACCMODE | O_CLOEXEC | O_CREAT | O_EXCL | O_NONBLOCK. Handle O_DIRECTORY (ENOTDIR) before that. [flags.c]
- 466 (low): lseek() on a queue accepts negative positions, and read() then returns other memory. Fix: Compute the new position in a local variable, and fail with EINVAL without changing `position` if it is negative. Also in fhandler/virtual.cc. [lseekneg.c]
- 861 (low): The signal of mq_notify() has si_code SI_QUEUE instead of SI_MESGQ. Fix: Fill a siginfo_t with si_code = SI_MESGQ and the value, and call sig_send() with it instead of sigqueue(). [sicode.c]
- 631 (low): mq_timedreceive() and mq_timedsend() time out at once if tv_sec is very large. Fix: Limit tv_sec to (INT64_MAX - FACTOR) / NS100PERSEC - 1 in timespec_to_filetime() and in pthread_convert_abstime(). Also in thread.cc, times.cc. [longmax.c]
- Listed elsewhere: 60 (posix_ipc.cc:202, mqdot.c).

## winsup/cygwin/aio.cc

[Programs and details](../../prime/bugs/aio/bugs.md)

- 453 (high): Queued AIOs are finished twice: double notifications, results reported before the data is there. Fix: Keep the return value of asyncread()/asyncwrite() in a local variable in aioworker(), and if it isn't -1, just continue: aiowaiter() finishes every AIO that was started. With this change in the DLL, twice.c, stale.c and lost.c printed ok. [twice.c]
- 781 (high): aio_suspend() and lio_listio(LIO_WAIT) don't wait for the AIOs. Fix: Drop the aio_liocb condition, and wait for an event or condition variable that is signalled whenever an AIO is finished or cancelled, interruptible by signals, instead of sigtimedwait(). lio_listio() must then also handle the return value -1, which it would use as an index (996). [suspend.c]
- 236 (high): A finished struct aiocb is still used: crash or hang if freed, EAGAIN if reused. Fix: In aiowaiter() and aioworker(), copy aio_sigevent and aio_liocb and release the slot first, then set aio_rbytes and, as the last access, aio_errno, and only then notify with the copies. [uaf.c]
- 498 (high): aio_read() on a pipe or socket counts as finished while it still waits for data. Fix: Keep the error of asyncread()/asyncwrite() in a local variable, and leave aio_errno at EINPROGRESS until the synchronous read() or write() is done. [pipe.c]
- 685 (high): SIGEV_THREAD never calls the function if sigev_signo is 0. Fix: Only do this if sigev_notify is SIGEV_SIGNAL (which is 0, so a zeroed sigevent still doesn't signal). Tried in a changed DLL: thread0.c printed ok. [thread0.c]
- 315 (high): aio_write() with O_APPEND overwrites the file at aio_offset instead of appending. Fix: If the descriptor has O_APPEND, queue the AIO and let the worker use write() instead of pwrite(), in the order of the calls. [append.c]
- 197 (high): aio_read() or aio_write() after lio_listio() changes freed memory through an old aio_liocb. Fix: Let aio_read() and aio_write() set aio_liocb to NULL, and lio_listio() call an internal function that takes the list as an argument. [liststale.c]
- 933 (high): lio_listio(LIO_NOWAIT) keeps a pointer to the caller's sigevent, which may be gone later. Fix: Store a copy of `*sig` in the allocated block. struct `__liocb` is in the public aio.h, but only the DLL allocates it, so it can grow. [listsig.c]
- 600 (high): aio_cancel() returns AIO_ALLDONE for AIOs in progress, and for a closed descriptor. Fix: Check the descriptor first. After the loop, return AIO_NOTCANCELED if a slot in evt_aiocbs belongs to a matching AIO that isn't done; a worker must mark what it has taken from the queue, too. [cancel2.c]
- 558 (medium): aio_cancel() crashes if the process hasn't used another aio function before. Fix: If aioinitialized isn't negative, call aioinit(), or return AIO_ALLDONE after checking the descriptor. [cancel.c]
- 238 (medium): aio_read() at the end of a file fails with ENODATA instead of returning 0. Fix: Treat STATUS_END_OF_FILE in aiowaiter() as success with 0 bytes, as fhandler_disk_file::pread() does. Tried in a changed DLL: eof.c printed ok. [eof.c]
- 710 (medium): An AIO that fails to start stays in progress forever, and 8 of them block all AIO. Fix: In asyncread() and asyncwrite(), release the slot if pread()/pwrite() fails without having set the event, and in the default: branches of aio_read() and aio_write() (900) store the error in aio_errno. [slotleak.c]
- 958 (medium): lio_listio(LIO_NOWAIT) never notifies if one of its AIOs fails or is cancelled. Fix: Move the code that decrements lio_count and notifies at 0 into a function, and also call it for failed, skipped and cancelled AIOs. Start with a count of nent + 1, and drop the extra one at the end of lio_listio(). [listfail.c]
- 641 (medium): aio_fsync() ignores earlier aio_write()s, never notifies, and can leave an old error. Fix: Queue it as an operation of its own, which a worker runs once all earlier AIOs of the descriptor are done, and finish it like the others: set aio_rbytes and aio_errno, then notify. [fsync.c]
- 426 (medium): Several aio_write()s to one pipe or socket can arrive in the wrong order. Fix: Let a worker skip queued AIOs whose descriptor another worker is using for a synchronous read() or write(), so that there is one at a time per descriptor, in the order of the queue. [order.c]
- 506 (medium): aio_read() on a pipe or socket overwrites aio_nbytes, so the next read is too short. Fix: Pass a local copy of aio_nbytes to cfd->read(), and take the result from it. [nbytes.c]
- 999 (medium): lio_listio(LIO_WAIT) returns 0 although one of the AIOs failed. Fix: After waiting, return -1 with EIO if aio_error() of any AIO in the list isn't 0. This needs the fixes for aiosuspend() and for AIOs that fail to start. [waiterr.c]
- 126 (low): Each SIGEV_THREAD notification leaks a pthread_attr. Fix: Call pthread_attr_destroy (&default_attr) after pthread_create() if default_attr was used. Also in posix_timer.cc. [attrleak.c]
- 339 (low): Threads that use AIO for the first time at the same moment can hang. Fix: Use InterlockedCompareExchange (&aioinitialized, 1, 0) instead of adding 1, and let the others wait until the value is negative. Only shown with a changed DLL. [init.c]
- Listed elsewhere: 493 (fhandler/disk_file.cc:1973, pwrite_threads.c), 284 (fhandler/disk_file.cc:1847, aio_pread.c).
