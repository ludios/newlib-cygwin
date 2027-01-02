# Bugs found in winsup/cygwin/libc/mtx.c

[README.md](../README.md) explains this.

## mtx_timedlock() that times out while the owner unlocks lets two threads hold the mutex

- Line 87, high, ran on Windows. The list has it at winsup/cygwin/thread.cc:1848, because [that file](../thread/bugs.md) has the same bug.
- Problem: The cause is in pthread_mutex::lock() in winsup/cygwin/thread.cc. If the wait times out, but the owner unlocks before the waiter has taken back its count in lock_counter, unlock() still sees a waiter and sets the event, and then the waiter leaves without consuming it. The event stays set on a free mutex, so the next thread that has to wait gets the mutex at once, although another thread holds it.
- Example: Three threads call mtx_timedlock() on one mutex with timeouts of 0 to 3 ms, hold it for 0 to 3 ms, and unlock it. Actual: within about a second, several threads are in the critical section at once. Expected: never more than one, as on Linux, and as with a DLL that has the fix (0 times in 15 s).
- Fix: In pthread_mutex::lock() in thread.cc, after a timeout, decrement lock_counter with InterlockedCompareExchange() only while it is greater than 1. If it is 1, the owner has just unlocked the mutex and the event is or will be set for this thread, so wait for the event without a timeout, take the mutex and return 0.
- Also in: thread.cc
- Run: `T=60 ./run libc-mtx/timedrace.c`
- Printed:

		BUG: 72 times, a thread got the mutex while another one had it, expected 0 (800 locks, 83 timeouts, 1.1 s)

## mtx_init() leaks its mutex attribute object, 32 bytes per call

- Line 65, medium, ran on Windows.
- Problem: mtx_init() calls pthread_mutexattr_init(), but never pthread_mutexattr_destroy(). On Cygwin, pthread_mutexattr_init() allocates an object on the program's heap, so each call of mtx_init() loses 32 bytes, which mtx_destroy() can't free. A program that creates a mutex per object or per connection grows forever.
- Example: Call mtx_init(&m, mtx_plain) and mtx_destroy(&m) 1000000 times. Actual: mallinfo().uordblks has grown by 32000000 bytes. Expected: 0, as on Linux.
- Fix: Call pthread_mutexattr_destroy(&attr) after pthread_mutex_init(), also if settype or init failed. FreeBSD's current lib/libstdthreads/mtx.c does exactly this.
- Run: `./run libc-mtx/attrleak.c`
- Printed:

		BUG: 1000000 times mtx_init() and mtx_destroy() leave 32000000 bytes allocated, expected 0

## mtx_timedlock() with a time in the very far future times out at once

- Line 87, medium, ran on Windows. The list has it at winsup/cygwin/thread.cc:2385, because [that file](../thread/bugs.md) has the same bug.
- Problem: The cause is in pthread_convert_abstime() in winsup/cygwin/thread.cc. It multiplies tv_sec by 10000000 without checking for overflow, so a very large tv_sec turns into a time in the past. Programs that use the largest time_t to say "wait forever" get thrd_timedout immediately.
- Example: Another thread holds the mutex for 1 s; call mtx_timedlock(&m, &(struct timespec){ INT64_MAX, 0 }). Actual: it returns thrd_timedout (5) at once. Expected: it waits and returns thrd_success (4), as on Linux. The time 1000000000000 still works, 9223372036000 doesn't.
- Fix: In pthread_convert_abstime() in thread.cc, limit tv_sec to a value for which the result, including FACTOR, still fits into 63 bits, before multiplying.
- Also in: thread.cc
- Run: `./run libc-mtx/farfuture.c`
- Printed:

		BUG: mtx_timedlock() until tv_sec 9223372036854775807 returned 5, expected thrd_success (4); thrd_timedout is 5

## mtx_destroy() of a mutex that is still locked silently leaks it and its handle

- Line 43, low, ran on Windows.
- Problem: pthread_mutex_destroy() refuses a locked mutex with EBUSY, and mtx_destroy() ignores that, so the mutex object and its Windows event handle are never freed. POSIX leaves destroying a locked mutex undefined, but C11 (7.26.4.1) only forbids that threads are blocked waiting for it, and says that mtx_destroy() releases all resources. On Linux, nothing is lost.
- Example: Do mtx_init(), mtx_lock() and mtx_destroy() 10000 times. Actual: the process has 10000 more handles. Expected: about 0, as without the mtx_lock().
- Fix: Maybe none, as C doesn't allow it. Don't unlock the mutex if pthread_mutex_destroy() returns EBUSY, because another thread may own it.
- Run: `./run libc-mtx/destroylocked.c`
- Printed:

		BUG: locked 1: 10000 handles more, expected about 0

## What else was checked

I checked all six functions of mtx.c, the pthread code in thread.cc and cygwait.cc behind them, FreeBSD's current version and the C11 text, and compared lock, trylock, timedlock and unlock for all four mutex types, signals during mtx_lock(), and mutual exclusion without timeouts with Linux: these behave the same, except for a negative tv_sec, for which mtx_timedlock() returns thrd_error and glibc thrd_timedout (not reported, as no real program does that). That mtx_recursive alone is refused is on purpose, as commit fc352c07ad4b says. The first and third bug are in thread.cc, and the agent for that file has found them, too (its timedlock.c and farfuture.c), so they should only be listed once. With a changed DLL, tentative fixes for the first, second and fourth bug made their programs print ok; the original DLL is back in place, and all four programs showed their bugs with it again.
