# Bugs found in winsup/cygwin/thread.cc

[README.md](../README.md) explains this.

## pthread_mutex_timedlock() timing out during an unlock lets two threads own the mutex

- Line 1848, high, ran on Windows.
- Problem: unlock() decrements lock_counter, sees a waiter and sets the event. If that waiter has just timed out, lock() only decrements lock_counter again and returns ETIMEDOUT, so the event stays set although the mutex is free. At the next contention the waiter gets through at once, and two threads are inside; after that, lock_counter can stay off by one.
- Example: Thread A unlocks a mutex in the same timer tick in which thread B's pthread_mutex_timedlock() times out. Then A locks it again, and B's pthread_mutex_lock() returns while A still has it, instead of waiting.
- Fix: After a timeout, give up only with a compare-and-exchange from n to n - 1 while lock_counter > 1. If it is 1, the owner has already unlocked the mutex for this thread, so wait for the event and take the mutex. (Tried in a changed DLL: no failure in 1258 rounds.)
- Run: `./run thread/timedlock.c`
- Printed:

		BUG: after 2 rounds and 2 timeouts, two threads had the mutex at the same time 1 times, expected 0

## Two threads' first use of a PTHREAD_RWLOCK_INITIALIZER lock creates two locks

- Line 2444, high, ran on Windows.
- Problem: `pthread_rwlock_*lock()` checks for the static initializer without a lock and then calls pthread_rwlock::init(), which doesn't check again once it has rwlock_initialization_lock, unlike pthread_mutex::init(). So both threads create an object, the second one replaces the first, and each thread locks its own. Both have the write lock, and pthread_rwlock_unlock() fails with EPERM.
- Example: Two threads call pthread_rwlock_wrlock() on the same new static rwlock at the same moment. Both return 0 and run at the same time; one should wait.
- Fix: When called for a static initializer, check is_initializer (rwlock) again after taking rwlock_initialization_lock, and do nothing if it isn't one anymore. (Tried in a changed DLL: 0 of 5000.)
- Run: `./run thread/rwinit.c`
- Printed:

		BUG: with 2049 of 5000 new rwlocks, both threads had the write lock, and 2099 calls of pthread_rwlock_unlock() failed, expected 0 and 0

## sem_timedwait() returns the error number instead of -1 and doesn't set errno

- Line 2885, high, ran on Windows.
- Problem: semaphore::clockwait() returns the result of pthread_convert_abstime() directly, as the pthread functions do. But sem_timedwait() and sem_clockwait() must return -1 and set errno. A program that compares with -1 believes that it has got the semaphore.
- Example: sem_timedwait() on a semaphore with value 0 and a time that has already passed returns 116 with errno EAGAIN, expected -1 with errno ETIMEDOUT. With tv_nsec = -1 it returns 22, expected -1 with errno EINVAL.
- Fix: In semaphore::clockwait(), replace `return err` by set_errno (err) and return -1, and do the same with EINVAL after the `__except`. (The first part was tried in a changed DLL and works.)
- Run: `./run thread/semtimed.c`
- Printed:

		BUG: time has passed: sem_timedwait() returned 116, errno 11 (Resource temporarily unavailable); expected -1, errno ETIMEDOUT (116)

## fork() hangs while another thread waits for input in fgets() or getchar()

- Line 2151, high, ran on Windows.
- Problem: pthread::atforkprepare() calls `__fp_lock_all()`, which waits for the lock of every open FILE. A thread that waits in a stdio read holds the lock of its stream, so fork() waits until input comes, perhaps forever. Meanwhile it holds the lock of the list of streams, too, so fopen() in other threads also has to wait.
- Example: One thread waits in fgets() on a pipe or on stdin, another one calls fork(). fork() doesn't return until input arrives; on Linux it returns at once.
- Fix: In `__fp_lock()` of newlib/libc/stdio/findfp.c, use `_ftrylockfile()` and go on without the streams that are in use; the child resets all mutexes anyway, and unlocking a stream that wasn't locked only returns EPERM. (Not tried.)
- Run: `./run thread/forkstdin.c`
- Printed:

		BUG: while another thread waits in fgets(), fork() didn't return in 5 s, expected it to return at once

## Process crashes and loses buffered output if the last thread to end is detached

- Line 561, high, ran on Windows.
- Problem: pthread::exit() deletes the object of a detached thread and then calls ::exit (0) if it was the last thread. `_my_tls.tid` still points to the freed object, so the first cancellation point in exit(), such as the write() that empties stdout, makes a virtual call through freed memory.
- Example: main prints to a pipe or file, creates a thread, detaches it and calls pthread_exit(). When the thread ends, the process dies of SIGSEGV and the output is lost; expected are the output, the atexit() handlers and status 0.
- Fix: Delete the object only after the decrement of threadcount has shown that other threads remain, and then set `_my_tls.tid` to the null pthread. (Tried.)
- Run: `./run thread/detachexit.c`
- Printed:

		BUG: the child wrote 0 bytes, and its status is 0xb, expected 26 and 0

## Child of fork() dies if another thread calls sem_init() meanwhile

- Line 2559, high, ran on Windows.
- Problem: fixup_before_fork() records the values of all semaphores before the memory is copied. A semaphore that another thread creates after that is copied with currentvalue -1, which the constructor has set. The child then calls CreateSemaphore() with -1, which fails, and ends with api_fatal().
- Example: One thread calls sem_init() and sem_destroy() in a loop, another one calls fork() 30 times. fork() succeeds, but 26 children end with "failed to create new win32 semaphore"; expected 0.
- Fix: Initialize currentvalue with value instead of -1 in the constructor for unnamed semaphores. (Tried in a changed DLL: no child failed.)
- Run: `./run thread/forksem.c`
- Printed:

		BUG: of 30 calls of fork(), 0 failed (-), and 26 children ended with an error, expected 0 and 0

## Readers stay blocked after a waiting pthread_rwlock_timedwrlock() has timed out

- Line 1541, high, ran on Windows.
- Problem: Readers wait as long as waiting_writers isn't 0. When wrlock() gives up with ETIMEDOUT, it decrements waiting_writers but doesn't call release(), so nobody wakes these readers. wrlock_cleanup(), for a cancelled writer, does call it.
- Example: A has a read lock, B waits in pthread_rwlock_timedwrlock() for 1 s, and C calls pthread_rwlock_rdlock(). After B's timeout C still waits, until A unlocks, which may be never; expected is that C gets the lock.
- Fix: Call release() before leaving wrlock() with ETIMEDOUT. (Tried.)
- Run: `./run thread/rwtimeout.c`
- Printed:

		BUG: 5 s after the writer gave up, the second reader still waits for the lock, expected it to have it

## Cleanup handler can run twice, and blocks pthread_cancel(), pthread_detach() and joining

- Line 1067, medium, ran on Windows.
- Problem: pop_cleanup_handler() calls the handler while it is still on the stack and while the thread's mutex is locked. If the handler of pthread_cleanup_pop (1) reaches a cancellation point or calls pthread_exit(), it runs again (pthread_exit() in it even repeats without end), and the mutex stays locked, so pthread_join() hangs. While a handler runs, pthread_cancel(), pthread_detach() and pthread_tryjoin_np() from other threads wait for it, which can be a deadlock (cleanuplock.c).
- Example: A thread with a pending cancellation calls pthread_cleanup_pop (1), and the handler calls close(): it runs twice, and pthread_join() never returns. Or main holds a mutex, calls pthread_cancel (t) and pthread_detach (t), and t's handler wants that mutex: main hangs. Linux does neither.
- Fix: Take the handler off cleanup_stack first, and call it without the thread's mutex. Only the thread itself uses that stack, so it needs no lock. (Tried in a changed DLL, both programs work.)
- Run: `./run thread/cleanuptwice.c`
- Printed:

		BUG: the cleanup handler ran 2 times, expected 1 / BUG: pthread_join() didn't return in 3 s (cleanuplock.c: BUG: main hangs in pthread_detach() while it has a mutex that the cleanup handler wants)

## pthread_create() always fails with EAGAIN if the guard size is 0

- Line 511, medium, ran on Windows.
- Problem: pthread_attr_setguardsize() accepts 0, which POSIX allows. But create_posix_thread() then calls VirtualAlloc() with a size of 0 for the guard pages, which fails, and treats that as an error. The cause is in winsup/cygwin/create_posix_thread.cc.
- Example: pthread_attr_setguardsize (&a, 0), then pthread_create (&t, &a, ...) returns EAGAIN (11), expected 0.
- Fix: In create_posix_thread(), skip the VirtualAlloc() of the guard pages if real_guardsize is 0. (Tried.)
- Run: `./run thread/guard0.c`
- Printed:

		BUG: pthread_attr_setguardsize (0) returned 0, and then pthread_create() 11 (Resource temporarily unavailable), expected 0 and 0

## Destructors of thread-specific data aren't called again for values that destructors set

- Line 1770, medium, ran on Windows.
- Problem: run_destructor() asks for another round only if the key whose destructor just ran has a value again. If a destructor sets the value of a key that came earlier in the table, that value's destructor never runs. iterate_dtors_once_more is also shared by all threads, so another thread that ends at the same time can reset it.
- Example: Key 2's destructor calls pthread_setspecific (key1, p). When the thread ends, key 1's destructor is called 0 times, expected once, as on Linux and as POSIX demands.
- Fix: Set the flag whenever a destructor was called, and make it a variable of the thread, e.g. in `_my_tls.locals`. (Tried.)
- Run: `./run thread/keydtor.c`
- Printed:

		BUG: the first key's destructor was called 0 times, expected 1

## pthread_key_delete() hangs in a destructor of the key, and in a forked child

- Line 1732, medium, ran on Windows.
- Problem: for_each() keeps the key's busy_cnt raised while the program's destructor runs, and ~pthread_key() waits until it is 0. So a destructor that deletes its own key waits for itself, and a thread that deletes a key waits for destructors in other threads. If another thread is in a destructor during fork(), busy_cnt stays raised in the child, where pthread_key_delete() then never returns (keyfork.c).
- Example: A destructor calls pthread_key_delete() for its own key, which POSIX allows explicitly: it never returns and uses a whole CPU. Linux returns at once.
- Fix: In run_destructor(), copy the function pointer and the value, drop busy_cnt while the destructor runs, and don't touch the key object afterwards. (Tried in a changed DLL, both programs work.)
- Run: `./run thread/keydelete.c`
- Printed:

		BUG: pthread_key_delete() in the destructor didn't return in 5 s, expected it to return at once (keyfork.c: BUG: pthread_key_delete() in the child hangs)

## Cancelling a thread in pthread_barrier_wait() blocks all other threads forever

- Line 3110, medium, ran on Windows.
- Problem: pthread_barrier::wait() uses pthread_cond_wait(), which is a cancellation point, although pthread_barrier_wait() must not be one. The cancelled thread ends with the barrier's mutex locked and is still counted in wt. Everyone who comes to the barrier later hangs.
- Example: Three threads use a barrier for 3, and the first one is cancelled while it waits. None of them passes the barrier; on Linux all three do.
- Fix: Disable cancellation with pthread_setcancelstate() around the loop with pthread_cond_wait(), and restore the old state afterwards. (Tried.)
- Run: `./run thread/barriercancel.c`
- Printed:

		BUG: 3 threads waited at a barrier for 3, one of them was cancelled: 0 passed it, expected 3

## pthread_once() hangs forever after its function was cancelled; exceptions end the process

- Line 2120, medium, ran on Windows.
- Problem: pthread::once() has no cleanup for a function that doesn't return normally, so a cancelled one leaves once_control->mutex locked and its state incremented. Also, pthread_once is exported as SIGFE, so a C++ exception can't pass it: std::call_once() with a function that throws ends the process without a message (oncethrow.cc, compile it with CC_ARGS="-static-libstdc++ -static-libgcc").
- Example: Thread A is cancelled in the function of pthread_once(), then thread B calls pthread_once(): it hangs. POSIX and Linux run the function again.
- Fix: Push a cleanup handler around init_routine() that unlocks the mutex and decrements the state. (Tried in a changed DLL, works for cancellation.) Exceptions also need an export that the unwinder can pass, as the NOSIGFE function qsort() has, and the same cleanup during unwinding.
- Run: `./run thread/oncecancel.c`
- Printed:

		BUG: the second pthread_once() hangs, and the function was called 1 times, expected 2 (oncethrow.cc: BUG: the first std::call_once() never came back, the second one didn't return, the process ended with status 0x4300)

## pthread_rwlock_clockrdlock() with CLOCK_MONOTONIC times out much too early

- Line 1462, medium, ran on Windows.
- Problem: rdlock() and wrlock() wait in a loop with the same relative timeout. cygwait() stores the remaining time in it as a positive number, which the next wait takes for an absolute time in the year 1601. So if a thread is woken but another one gets the lock first, its second wait ends at once with ETIMEDOUT.
- Example: A reader waits with CLOCK_MONOTONIC and a timeout of 10 s, and the writer unlocks and locks again after 0.5 s. The reader gets ETIMEDOUT after 0.5 s, expected is the lock or a wait of 10 s. Code inspection shows the same in pthread_rwlock_clockwrlock().
- Fix: Before the next wait in rdlock() and wrlock(), make a relative timeout negative again, or compute it anew in each round as `__pthread_cond_clockwait()` does. (The first was tried in a changed DLL, works.)
- Run: `./run thread/rwclock.c`
- Printed:

		BUG: pthread_rwlock_clockrdlock() with a timeout of 10 s returned 116 (Connection timed out) after 0.5 s, expected 0 or a wait of 10 s

## The child of `_Fork()` can't wait reliably, as its thread objects aren't repaired

- Line 2170, medium, ran on Windows.
- Problem: For `_Fork()`, atforkprepare() and atforkchild() are skipped entirely, not only the program's handlers. So MT_INTERFACE->fixup_after_fork() doesn't run in the child, and the event for cancelling the thread, and those of mutexes and semaphores, are handles that are invalid there or belong to something else. cygwait() waits for such a handle, too, and returns at once.
- Example: In the child of `_Fork()`, nanosleep() of 0.3 s returns at once or the child ends early, in 7 of 20 children; expected 0. An earlier version of the program also saw read() from a pipe fail with EBADF.
- Fix: Call the atfork functions for `_Fork()`, too (lock_pthread in local_includes/sigproc.h, dofork() in fork.cc), with an argument that makes them skip only the program's handlers. (Tried in a changed DLL: 0 of 20.)
- Run: `./run thread/_fork.c`
- Printed:

		BUG: in 7 of 20 children of _Fork(), nanosleep() didn't wait, expected 0

## pthread_cond_destroy() and pthread_barrier_destroy() fail with EBUSY after all threads were woken

- Line 4134, medium, ran on Windows.
- Problem: pthread_cond_destroy() returns EBUSY as long as waiting isn't 0, even if all waiters have been woken and are only on their way out. POSIX allows destroying a condition variable then, and its manual page has that as an example. pthread_barrier_destroy() right after pthread_barrier_wait() fails for the same reason, sometimes with the barrier half destroyed, so that it also fails later.
- Example: pthread_cond_broadcast(), pthread_mutex_unlock(), pthread_cond_destroy() returned EBUSY 199 times of 200. pthread_barrier_wait(), then pthread_barrier_destroy() in the same thread returned EBUSY 187 times of 200. Linux always returns 0.
- Fix: Let pthread_cond_destroy() wait until the woken threads have left, i.e. while waiting != 0 and waiting == pending, and return EBUSY only if others wait. pthread_barrier::destroy() must also wait until nobody uses its mutex.
- Run: `./run thread/conddestroy.c`
- Printed:

		BUG: pthread_cond_destroy() after pthread_cond_broadcast() failed with EBUSY 199 times of 200, expected 0 (barrierdestroy.c: failed 187 times of 200 with EBUSY)

## sem_close() destroys a named semaphore that the process has opened twice

- Line 2774, medium, ran on Windows. The list has it at winsup/cygwin/posix_ipc.cc:473, because [that file](../posix_ipc/bugs.md) has the same bug.
- Problem: semaphore::open() returns the same pointer if the process has already opened the semaphore, but doesn't count that. The first sem_close() frees the object and closes its handle, so the other user works with freed memory. sem_post() then does nothing and still returns 0.
- Example: a = sem_open (name, O_CREAT, 0600, 0); b = sem_open (name, 0); sem_close (a); sem_post (b); sem_getvalue (b, &v) returns -1 with EBADF, expected 0 and v = 1. glibc counts the calls.
- Fix: Count the opens in class semaphore, under the lock of the list. `_sem_close()` in posix_ipc.cc may only close the descriptor and delete the object when the count gets 0.
- Run: `./run thread/semclose.c`
- Printed:

		BUG: after one of two sem_close(), and sem_post(), sem_getvalue() returned -1 (Bad file descriptor), value 0, expected 0, value 1

## sem_wait() fails with EINTR although the signal handler has SA_RESTART

- Line 2661, medium, ran on Windows.
- Problem: `semaphore::_wait()` passes cw_sig_eintr to cygwait(), which returns for every signal without looking at SA_RESTART. Linux and POSIX restart sem_wait() and sem_timedwait() in this case. Programs that rely on that go on without having the semaphore.
- Example: A handler for SIGALRM with SA_RESTART runs during sem_wait(): it returns -1 with EINTR, expected is that it goes on waiting until sem_post().
- Fix: Use cw_sig instead of cw_sig_eintr. Then cygwait() calls the handler and only returns WAIT_SIGNALED if it has no SA_RESTART. (Not tried.)
- Run: `./run thread/semrestart.c`
- Printed:

		BUG: sem_wait() returned -1 (Interrupted system call), expected 0

## pthread_cond_timedwait() with a time that has passed never releases the mutex

- Line 4195, medium, ran on Windows.
- Problem: `__pthread_cond_clockwait()` returns ETIMEDOUT before it calls wait() if the time has passed. POSIX says that the function "shall nonetheless release and re-acquire the mutex". A loop that waits for a condition like this keeps the mutex forever, so the thread that wants to change the condition never gets it.
- Example: while (!ready) pthread_cond_timedwait (&c, &m, &past); while another thread wants m to set ready. It didn't get m in 5 s and 21 million calls; on Linux it had it after 4 calls.
- Fix: If pthread_convert_abstime() says ETIMEDOUT in the first round, call wait() once with a timeout of 0, which releases the mutex and also takes a signal that is already there.
- Run: `./run thread/pasttime.c`
- Printed:

		BUG: another thread didn't get the mutex during 21493061 calls of pthread_cond_timedwait()

## fork() after pthread_spin_init() with PTHREAD_PROCESS_SHARED kills every child

- Line 1933, medium, ran on Windows.
- Problem: pthread_spin_init() accepts PTHREAD_PROCESS_SHARED and stores it in the underlying pthread_mutex. In the child, `pthread_mutex::_fixup_after_fork()` calls api_fatal() for each such object. All other types refuse PTHREAD_PROCESS_SHARED with EINVAL.
- Example: pthread_spin_init (&l, PTHREAD_PROCESS_SHARED) returns 0, and after that each child of fork() ends with "doesn't understand PROCESS_SHARED mutex's" and status 1; expected a working child.
- Fix: Return EINVAL for PTHREAD_PROCESS_SHARED in pthread_spinlock::init(), as pthread_mutexattr_setpshared() does, because such a lock can't work between processes here. (Tried.)
- Run: `./run thread/spinshared.c`
- Printed:

		BUG: fork() returned a pid (-), the child's status is 0x1, expected success

## pthread_sigqueue() doesn't check the signal number: it hangs or ends the process

- Line 3373, medium, ran on Windows.
- Problem: Unlike pthread_kill() and sigqueue(), it passes any number on to sig_send(). Signal 0 makes the signal thread print "garbled signal pipe data", and the caller waits for an answer that never comes. Numbers of 65 and more end the process or hang. If sig_send() fails, the function returns -1 rather than an error number.
- Example: pthread_sigqueue (pthread_self (), 0, v) hangs, expected 0. With 65 the process ends with status 0x41, with 1000000 it hangs, and with -1 it returns 0; expected EINVAL for all three.
- Fix: Handle the number as pthread_kill() does: EINVAL outside 0 to `_NSIG` - 1, 0 for signal 0, and get_errno() if sig_send() returns -1.
- Run: `./run thread/sigq.c`
- Printed:

		BUG: pthread_sigqueue() with signal 0: hangs, expected 0 / BUG: pthread_sigqueue() with signal 65: ended the process, status 0x41, expected 22

## pthread_getattr_np() crashes for a thread that has ended but wasn't joined

- Line 3786, medium, ran on Windows.
- Problem: The function reads StackBase from the TEB of the thread, through the address from NtQueryInformationThread(). If the thread has ended, Windows has already freed that memory, and the process gets SIGSEGV. The thread ID is still valid until pthread_join().
- Example: pthread_create() with a function that returns at once, sleep (1), pthread_getattr_np (t, &a): the process dies of SIGSEGV. On Linux it returns 0.
- Fix: Only look at the TEB if the thread still runs, and inside `__try`, because it can end at any moment. Otherwise use thread->attr.stackaddr and stacksize, as if the query had failed.
- Run: `./run thread/getattr.c`
- Printed:

		BUG: the process that called pthread_getattr_np() ended with status 0xb, expected 0

## Enabling asynchronous cancellation doesn't act on a cancellation that is already pending

- Line 1018, medium, ran on Windows.
- Problem: pthread_cancel() only sets a flag and an event if cancellation is disabled or deferred. setcancelstate() and setcanceltype() don't look at the flag when they make the thread asynchronously cancellable. So a thread that only computes is never cancelled.
- Example: A thread disables cancellation, sets PTHREAD_CANCEL_ASYNCHRONOUS, gets pthread_cancel(), enables cancellation and then computes in a loop. It still runs after 3 s, and pthread_join() would hang; on Linux it ends at once.
- Fix: Call testcancel() at the end of setcancelstate() and setcanceltype() if canceltype is PTHREAD_CANCEL_ASYNCHRONOUS. (Tried.)
- Run: `./run thread/asyncpending.c`
- Printed:

		BUG: 3 s after enabling it, the thread with a pending cancellation still runs, expected it to end

## pthread_rwlock_rdlock() by the thread with the write lock hangs instead of returning EDEADLK

- Line 1455, medium, ran on Windows.
- Problem: rdlock() waits while there is a writer, without checking whether that is the calling thread itself. wrlock() does check that and returns EDEADLK. POSIX allows both, but glibc returns EDEADLK.
- Example: pthread_rwlock_wrlock (&l), then pthread_rwlock_rdlock (&l) in the same thread never returns. On Linux it returns EDEADLK at once.
- Fix: Return EDEADLK in rdlock() if writer == pthread::self(). (Tried.)
- Run: `./run thread/rwself.c`
- Printed:

		BUG: pthread_rwlock_rdlock() hangs, expected EDEADLK (45)

## pthread_create() truncates stack sizes of 4 GB and more to 32 bits

- Line 508, low, ran on Windows.
- Problem: pthread::create() stores the size in a ULONG, and create_posix_thread() in create_posix_thread.cc takes and computes it as ULONG. So a large stack silently becomes a small one, which then overflows, or the creation fails. A large `ulimit -s` takes the same path.
- Example: pthread_attr_setstacksize (&a, 0x100010000) and pthread_create() return 0, but the stack has only 0x20000 bytes. With 0x100000000, pthread_create() fails with EAGAIN. Linux gives both the full size.
- Fix: Use size_t for stacksize in pthread::create() and for stacksize and real_stacksize in create_posix_thread(). (Tried.)
- Run: `./run thread/bigstack.c`
- Printed:

		BUG: pthread_attr_setstacksize (0x100010000) returned 0, pthread_create() 0 (No error), the stack has 0x20000 bytes

## pthread_key_create() succeeds beyond PTHREAD_KEYS_MAX with keys that only half work

- Line 1701, low, ran on Windows.
- Problem: If all 1024 slots of the table are used, the constructor finds none but still leaves the object valid, with key_idx 0. Such a key's destructor is never called. Deleting it removes key 0 from the table, so that the first key's destructor isn't called anymore, either.
- Example: Calling pthread_key_create() until it fails gives 1085 keys, and the last 61 have no working destructor. After pthread_key_delete() of the last one, the first key's destructor is called 0 times, expected 1. Linux returns EAGAIN after 1024 keys.
- Fix: If the loop in the constructor finds no free slot, call TlsFree() and set magic to 0, so that pthread_key_create() returns EAGAIN. (Tried.)
- Run: `./run thread/keylimit.c`
- Printed:

		BUG: the destructors of 61 keys weren't called, expected 0 / BUG: after deleting the last key, the destructor of the first key was called 0 times, expected 1

## pthread_cond_wait() with an unlocked error-checking mutex waits instead of returning EPERM

- Line 229, low, ran on Windows.
- Problem: can_be_unlocked() says yes if the mutex has no owner, whatever its type. So for a PTHREAD_MUTEX_ERRORCHECK mutex that the thread doesn't hold, pthread_cond_wait() goes to sleep without the mutex. POSIX demands EPERM for this type; the FIXME above the function only hints at that.
- Example: pthread_cond_wait (&c, &m) with an unlocked PTHREAD_ERRORCHECK_MUTEX_INITIALIZER_NP mutex waits forever, expected EPERM.
- Fix: In can_be_unlocked(), accept no_owner() only if type isn't PTHREAD_MUTEX_ERRORCHECK.
- Run: `./run thread/condcheck.c`
- Printed:

		BUG: pthread_cond_wait() waits, expected it to return EPERM (1)

## pthread_cond_clockwait() and similar functions accept clocks that don't exist

- Line 2369, low, ran on Windows.
- Problem: pthread_convert_abstime() ignores the result of clock_gettime(). For an invalid clock it computes with an uninitialized struct timespec, so the wait lasts for a random time. CPU time clocks are also accepted and compared with the given time.
- Example: pthread_cond_clockwait (&c, &m, 12345, &ts) still waits after 3 s, and so does CLOCK_THREAD_CPUTIME_ID. pthread_rwlock_clockrdlock() with clock 12345 returns ETIMEDOUT. Linux returns EINVAL for all of them.
- Fix: Return EINVAL in pthread_convert_abstime() if clock_gettime() fails or if the clock is one for CPU time.
- Run: `./run thread/badclock.c`
- Printed:

		BUG: pthread_cond_clockwait() with clock 12345 still waits after 3 s, expected EINVAL (22)

## Timeouts with a huge tv_sec end at once, and a negative tv_sec gives EINVAL

- Line 2385, low, ran on Windows.
- Problem: pthread_convert_abstime() multiplies tv_sec by 10000000 without checking for overflow. With LONG_MAX, which programs use for "forever", the result is a time in the past. And valid_timespec() rejects a negative tv_sec, although only tv_nsec can make a time invalid.
- Example: pthread_mutex_timedlock() on a locked mutex with tv_sec = LONG_MAX returns ETIMEDOUT at once; expected is that it waits and gets the mutex. With tv_sec = -1 it returns EINVAL, expected ETIMEDOUT. sem_timedwait() has the first problem, too.
- Fix: Limit tv_sec to the largest value that fits (about 9e11) before the multiplication, and check only tv_nsec for validity.
- Run: `./run thread/farfuture.c`
- Printed:

		BUG: pthread_mutex_timedlock() with tv_sec = LONG_MAX returned 116 (Connection timed out), expected 0

## sem_timedwait() ignores a pending cancellation if it doesn't have to wait

- Line 2865, low, ran on Windows.
- Problem: semaphore::clockwait() has no pthread_testcancel(), unlike semaphore::wait(). If the semaphore is free or the time has passed, it returns without looking at a pending cancellation. POSIX lists it as a cancellation point, and glibc always checks.
- Example: A thread calls sem_timedwait() and sem_post() in a loop on a semaphore that is always free. It still runs 3 s after pthread_cancel(); on Linux it ends.
- Fix: Call pthread_testcancel() at the beginning of semaphore::clockwait(). (Tried.)
- Run: `./run thread/semcancel.c`
- Printed:

		BUG: 3 s after pthread_cancel(), the thread that calls sem_timedwait() all the time still runs, expected it to end

## A mutex that the forking thread has locked is unlocked in the child

- Line 1936, low, ran on Windows.
- Problem: `pthread_mutex::_fixup_after_fork()` resets every mutex to unlocked, also those that belong to the thread that called fork(). In the child that thread still believes that it has the mutex, but new threads can lock it, too. For rwlocks, the locks of the forking thread do stay.
- Example: pthread_mutex_lock (&m); fork(); then pthread_mutex_trylock (&m) in a new thread of the child returns 0, expected EBUSY as on Linux.
- Fix: In `_fixup_after_fork()`, if the mutex is locked and its owner is pthread::self(), keep recursion_counter and set lock_counter to 1.
- Run: `./run thread/forkmutex.c`
- Printed:

		BUG: main has the mutex since before fork(); in the child, pthread_mutex_trylock() in another thread returned 0, expected EBUSY (16)

## pthread_rwlock_tryrdlock() fails for a reader that could lock again, if a writer waits

- Line 1495, low, ran on Windows.
- Problem: tryrdlock() returns EBUSY if a writer waits, before it looks whether the calling thread already has a read lock. rdlock() looks at that first and succeeds at once. POSIX says that tryrdlock may only fail if rdlock would have blocked.
- Example: A thread has a read lock, another one waits in pthread_rwlock_wrlock(). In the first thread, pthread_rwlock_tryrdlock() returns EBUSY, but pthread_rwlock_rdlock() returns 0; Linux returns 0 for both.
- Fix: Call lookup_reader() first in tryrdlock(), and return EBUSY only if the thread isn't a reader yet. (Tried.)
- Run: `./run thread/tryrd.c`
- Printed:

		BUG: for a thread that has a read lock while a writer waits, pthread_rwlock_tryrdlock() returned 16, pthread_rwlock_rdlock() 0, expected 0 and 0

## The name given with pthread_setname_np() is never freed when the thread ends

- Line 1136, low, ran on Windows.
- Problem: pthread_setname_np() stores a strdup() of the name in thread->attr.name. Neither ~pthread() nor ~pthread_attr() frees it. A program that starts and names many threads loses 32 bytes for each of them.
- Example: Starting, naming and joining 1000 threads leaves 32000 bytes allocated, expected 0. Without names, nothing is left.
- Fix: Call free (name) in ~pthread_attr(); only pthread_setname_np() ever sets name.
- Run: `./run thread/setname.c`
- Printed:

		BUG: 1000 threads with names, which were joined, left 32000 bytes allocated, expected 0

## pthread_setname_np() accepts a name of 16 characters, which is then cut off

- Line 3238, low, ran on Windows.
- Problem: The limit of 16 on Linux includes the NUL at the end, so a name of 16 characters must give ERANGE. The check uses > instead of >=. pthread_getname_np() with the usual buffer of 16 bytes then returns only 15 characters without an error.
- Example: pthread_setname_np (pthread_self (), "0123456789abcdef") returns 0, expected ERANGE. After that, pthread_getname_np() gives "0123456789abcde".
- Fix: Compare with strlen (name) >= THRNAMELEN.
- Run: `./run thread/setname.c`
- Printed:

		BUG: pthread_setname_np() with 16 characters returned 0, then the name is "0123456789abcde", expected ERANGE (34)

## pthread_kill() returns ESRCH for an ended thread that wasn't joined yet

- Line 3341, low, ran on Windows.
- Problem: The ID of a thread is valid until it is joined, so pthread_kill() must not fail with ESRCH just because the thread has ended; the rationale of POSIX calls that error inappropriate here. glibc returns 0 since 2.34. A program that treats any error as fatal fails if the thread ends at the wrong moment.
- Example: pthread_kill (t, SIGUSR1) after t has returned from its function but before pthread_join() returns 3 (ESRCH), expected 0.
- Fix: Return 0 instead of ESRCH if the thread object is valid but the thread has ended.
- Run: `./run thread/killended.c`
- Printed:

		BUG: pthread_kill() returned 3 (No such process), expected 0

## pthread_getattr_np() calls a thread detached while another one waits in pthread_join()

- Line 2276, low, ran on Windows.
- Problem: pthread::join() sets attr.joinable to PTHREAD_CREATE_DETACHED while it waits, to keep others from joining. pthread_getattr_np() copies that field. So a joinable thread sees itself as detached.
- Example: main waits in pthread_join (t), and t calls pthread_getattr_np() and pthread_attr_getdetachstate(): PTHREAD_CREATE_DETACHED, expected PTHREAD_CREATE_JOINABLE.
- Fix: In pthread_getattr_np(), report PTHREAD_CREATE_JOINABLE if thread->joiner is set and isn't the thread itself.
- Run: `./run thread/joinattr.c`
- Printed:

		BUG: pthread_attr_getdetachstate() says PTHREAD_CREATE_DETACHED, expected PTHREAD_CREATE_JOINABLE

## pthread_barrier_init() leaks the barrier object if it fails

- Line 4549, low, ran on Windows.
- Problem: The function stores a new object in `*bar` before it checks the arguments, and doesn't delete it if init() fails. Each failing call loses 64 bytes and leaves a pointer to an uninitialized barrier in `*bar`.
- Example: 1000 calls of pthread_barrier_init (&b, NULL, 0), which return EINVAL as they should, leave 64000 bytes allocated, expected 0.
- Fix: If init() returns an error, call delete_and_clear (bar) before returning it.
- Run: `./run thread/barrierinit.c`
- Printed:

		BUG: 1000 calls of pthread_barrier_init() that returned 22 left 64000 bytes allocated, expected 0

## What else was checked

I read all of thread.cc and what it depends on, and each reported bug was shown on Windows with the unchanged DLL, while the same program prints ok on Linux; where a fix says so, I also tried it in a changed DLL, and the original DLL is back in place. These suspicions were wrong: thread-specific values mixed up when two threads fork (the stdio lock serializes them), garbage in new keys after fork() (operator new clears the memory), and lost wakeups in condition variables and rwlocks without timeouts (stress tests found none, nor handle leaks). I left out that pthread_getschedparam() always says SCHED_FIFO and that SCHED_OTHER is refused, as it looks like a missing feature. I didn't settle whether freed memory is used when pthread_cond_destroy() succeeds while the last woken thread is still leaving wait(); the code suggests it, but the window is tiny.
