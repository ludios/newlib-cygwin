# Bugs found in winsup/cygwin/posix_timer.cc

[README.md](../README.md) explains this.

## Interval timer silently stops forever once one of its queued signals is discarded

- Line 171, high, ran on Windows.
- Problem: After sending a signal, the timer thread only counts overruns until disarm_overrun_event() runs, which happens when that signal gets delivered. But pending_signals::add() in sigproc.cc (line 1444) drops the signal if the same signal number is already pending and the handler has no SA_SIGINFO, and sigaction() with SIG_IGN removes pending ones (pending_signals::clear(), line 454). Nobody calls disarm_overrun_event() then, so overrun_count stays armed and the timer never sends a signal again.
- Example: Two timer_create() timers of 20 ms with SIGALRM and a plain handler: after 5 s, one of them sends 0 signals per second instead of 50. The same happens if kill(getpid(), SIGALRM) is pending when a setitimer() timer expires (coalesced.c), or if the signal is set to SIG_IGN with sigaction() for a moment while one of the timer is pending (sigign.c).
- Fix: In sigproc.cc, call disarm_overrun_event() of the timer whenever pending_signals::add() or pending_signals::clear() discards a packet with SI_TIMER. Together with sending the signal outside of srwlock (see the deadlock below), this made all three programs print ok with a changed DLL.
- Run: `./run posix_timer/twotimers.c`
- Printed:

		BUG: two timers of 20 ms, after 5 s: 50 and 0 signals in 1 s, expected about 50 each

## Signal still pending after timer_delete() makes the DLL use the freed timer

- Line 544, high, ran on Windows.
- Problem: A queued timer signal carries a pointer to its timer_tracker. timer_delete() frees that memory with HeapFree() but leaves the signal in the queue. When the signal is delivered later, call_signal_handler(), sigwait_common() or sigpacket::process() calls disarm_overrun_event() on the freed memory, which takes a lock there and writes to it.
- Example: Block SIGUSR1, let a 10 ms interval timer expire, timer_delete(), then unblock SIGUSR1. If the process heap has reused the block, 8 or 12 bytes of it get overwritten, or the process crashes with SIGSEGV or hangs, depending on the contents. Expected: nothing of this.
- Fix: Keep a list of the living timers under a global lock, and let the three callers of disarm_overrun_event() look up si_tid in it first, holding the lock during the call. Or remove the timer's packets from the signal queue and from each thread's infodata in timer_delete().
- Run: `./run posix_timer/deletepending.c`
- Printed:

		byte 136 of the block changed from 0x00 to 0xff / BUG: the child ended with status 0xb, expected 0 / BUG: the child hangs, expected that it ends

## SIGEV_THREAD timer keeps a pointer to the program's attributes; later timer_delete() hangs

- Line 50, high, ran on Windows.
- Problem: timer_create() copies struct sigevent, but only the pointer sigev_notify_attributes, and uses it at each expiration. If the program has destroyed the attributes, or they were on a stack frame that is gone, pthread_create() fails, and line 208 returns without releasing srwlock and without auto_release(). So the function is never called, and every later call for this timer hangs. glibc copies the attributes and forces PTHREAD_CREATE_DETACHED; here, attributes that only set a stack size give joinable threads, and each expiration leaks 3 handles (joinable.c).
- Example: pthread_attr_init(&attr); timer_create() with SIGEV_THREAD and &attr; pthread_attr_destroy(&attr); timer_settime() with 50 ms; then timer_delete(). Actual: 0 calls of the function, and timer_delete() never returns. Expected: about 20 calls per second, and timer_delete() returns.
- Fix: Copy the attributes into the timer_tracker in timer_create(), with the detach state set to PTHREAD_CREATE_DETACHED. If pthread_create() fails, disarm the overrun count and go on like after a successful call, instead of returning with the lock held.
- Run: `./run posix_timer/attr.c`
- Printed:

		BUG: 0 expirations of the 50 ms timer in 1 s, expected about 20 (res 0) / BUG: timer_delete() hangs, expected that it returns

## timer_delete() while a SIGEV_THREAD thread starts: thread uses the freed timer and crashes

- Line 106, medium, ran on Windows.
- Problem: The notification thread gets a pointer to the timer_tracker and reads the function and the value from it, and takes its lock, when it starts running. The timer thread doesn't wait for that, so timer_delete() can free the timer before.
- Example: In a loop: create a SIGEV_THREAD timer that expires at once, wait for up to about 50 us, timer_delete(). Actual: SIGSEGV in ntdll's lock functions as soon as the memory gets reused. Without any HeapAlloc() in the program (nd2.c), 2 of 10 runs with 1000 rounds still ended abnormally. Expected: no crash.
- Fix: Pass the thread its own copy of the function and the value, and let the timer live until the thread has called disarm_overrun_event(), e.g. with a reference count in timer_tracker.
- Run: `T=60 ./run posix_timer/notifydelete.c`
- Printed:

		BUG: the child ended with status 0xb, expected 0

## timer_settime() hangs if two threads re-arm the same timer at the same time

- Line 35, medium, ran on Windows.
- Problem: cancel() sets cancel_evt, releases srwlock, and then waits for sync_thr. Between the last two, another thread can run all of timer_settime(): it resets both events and starts a new timer thread. The first caller then waits for that new timer thread, which only ends when the timer expires once, or never with an interval.
- Example: Two threads call timer_settime (t, 0, 1000 s) on one timer at the same time, in rounds. After 40 to 1100 calls, one of them doesn't return. Linux does 6 million such calls without a problem. alarm() and setitimer() use the same code.
- Fix: Hold a second SRWLOCK during the whole of settime(), and in the destructor, so that only one thread at a time cancels and re-arms. With such a DLL, 2 * 338970 calls went through without a hang.
- Run: `T=100 ./run posix_timer/tworearm.c`
- Printed:

		BUG: after 72 and 71 calls, a timer_settime() hangs for 3 s, expected that it returns

## Deadlock of signal thread and timer thread; not even SIGKILL ends the process

- Line 182, medium, ran on Windows.
- Problem: The timer thread calls sig_send() while it holds srwlock, and sig_send() waits for the mutex of the main thread's `_cygtls` in find_tls(). If the signal is ignored, sigpacket::process() holds that mutex and calls disarm_overrun_event(), which waits for srwlock. Normally no second signal is sent before the first one is processed, but re-arming resets overrun_count while a signal is still on its way.
- Example: signal (SIGUSR1, SIG_IGN), then call timer_settime() in a loop with an absolute time that has passed. Within the first 1000 calls, the process hangs forever, and kill -9 has no effect. Expected: it goes on. With relative times of 1 ms, 20000 rounds didn't show it.
- Fix: In thread_func(), do the bookkeeping for one-shot timers first, release srwlock, and only then call sig_send(). With such a DLL, the program did all 500000 calls.
- Run: `T=90 ./run posix_timer/ignlock.c`
- Printed:

		BUG: the child hangs after more than 0 calls of timer_settime() / after SIGKILL: waitpid() = 0. gdb: signal thread in disarm_overrun_event() called by sigpacket::process(), timer thread in find_tls() called by sig_send() from thread_func().

## timer_gettime() and getitimer() return negative remaining times

- Line 254, medium, ran on Windows.
- Problem: gettime() returns the stored expiration time minus now, without a lower limit. Windows timers expire up to 15.6 ms late, and the stored time is only advanced after that, so the difference is negative in between. Linux never returns a negative time.
- Example: setitimer() with 20 ms, and getitimer() in a loop: 40 % of the results have a negative tv_usec, down to -15758. For a 1 ms timer, it is nearly always negative. timer_gettime() right after arming a timer with an absolute time one hour ago returns {-3600, -58800}. Expected: 0 or more.
- Fix: If the remaining time of an armed timer isn't positive, return the smallest time (1 ns, or 1 us for getitimer()), as Linux does.
- Also in: timerfd.cc
- Run: `./run posix_timer/negative.c`
- Printed:

		BUG: getitimer() on a 20 ms timer: 9563413 of 23885905 times negative, least tv_usec -15758, expected none

## Timers with a huge time, such as LONG_MAX seconds, expire at once

- Line 347, medium, ran on Windows.
- Problem: The seconds are multiplied by 10000000 without an overflow check. LONG_MAX seconds become -10000000 units, which NtSetTimer() takes for a time in the year 1601. A huge it_interval gives a negative period: timer_settime() fails with EINVAL and leaves settime() at line 403 without releasing srwlock, so the next call for the timer hangs.
- Example: timer_settime() or setitimer() with it_value.tv_sec = LONG_MAX, meaning never: the signal comes immediately, on Linux never. With it_interval.tv_sec = LONG_MAX and it_value of 100 ms: EINVAL, and then timer_delete() hangs. On Linux, the timer expires once after 100 ms.
- Fix: Limit tv_sec of both times before the conversion, to a value that leaves room for adding the current time and FACTOR. Release srwlock on the error paths of settime(), too.
- Also in: timerfd.cc
- Run: `./run posix_timer/never.c`
- Printed:

		BUG: timer_settime (LONG_MAX seconds) = 0, expired 1 times within 1 s, expected 0

## timer_gettime() returns garbage for a timer that was never armed

- Line 43, medium, ran on Windows.
- Problem: The constructor doesn't initialize time_spec, and the memory comes from HeapAlloc() without HEAP_ZERO_MEMORY. If the heap block was used before, gettime() takes the timer for an armed one. This also affects the old value that the first timer_settime() returns.
- Example: Create and delete 100 timers, create new ones, and call timer_gettime() on them: it returns e.g. it_value {-7059, -772170500}. Expected: zeros, as on Linux.
- Fix: Clear time_spec in the constructor.
- Run: `./run posix_timer/fresh.c`
- Printed:

		BUG: new timer: it_value {-7059, -772170500}, it_interval {1078416, 140718417847984}, expected zeros

## Each expiration of a SIGEV_THREAD timer without attributes leaks 80 bytes

- Line 200, medium, ran on Windows.
- Problem: thread_func() calls pthread_attr_init() for each expiration, which allocates an object with malloc(), but never pthread_attr_destroy(). A program with a fast periodic timer grows without limit.
- Example: SIGEV_THREAD timer of 1 ms with sigev_notify_attributes = NULL, for 8 s: 505 expirations leave 40400 more bytes of malloc() in use. That is up to about 400 MB per day. Expected: none, as on Linux.
- Fix: Call pthread_attr_destroy (&default_attr) after pthread_create(). Or create the detached attributes only once, in timer_create().
- Run: `./run posix_timer/leak.c`
- Printed:

		BUG: 505 expirations, 40400 more bytes of malloc() in use, i.e. 80.0 per expiration, expected 0

## Timer armed before exec kills the new program if a Windows program started the process

- Line 182, medium, ran on Windows.
- Problem: If the parent isn't a Cygwin process, the old process stays as a stub after exec, and its timer threads go on. sig_send() passes their signals on to the new program, although POSIX says that exec deletes these timers. The signal contains the old process's pointer to the timer, and disarm_overrun_event() in the new program crashes with it.
- Example: cmd.exe starts a program that calls timer_create(), timer_settime() with 2 s, and execl(). After 2 s, the new program dies with SIGSEGV, with or without a handler for the signal. Expected: it runs to its end. With a Cygwin parent, it does.
- Fix: In thread_func(), don't notify if have_execed is set, unless the timer is itimer_tracker. For that one, whose alarm should survive exec, don't send SI_TIMER with a pointer, but e.g. SI_KERNEL.
- Run: `./run posix_timer/execstub.c`
- Printed:

		BUG: new program with a handler: killed by the old program's timer, exit status 0xb00, expected 0

## Invalid pointer in timer_gettime() or timer_settime() leaves the timer locked; wrong errno

- Line 290, low, ran on Windows.
- Problem: gettime() writes to the program's memory while it holds srwlock. A fault jumps to `__except`, which doesn't release the lock, so the timer stops and each later call for it hangs. Also, settime() returns -1 after a fault, and timer_settime() turns that into errno 1, i.e. EPERM instead of EFAULT.
- Example: timer_gettime (t, (void `*)` 16) fails with EFAULT, but the next timer_gettime() or timer_delete() never returns. timer_settime() with an invalid pointer fails with EPERM. Linux: EFAULT, and the timer stays usable.
- Fix: Fill a local itimerspec under the lock, and copy it to the program's memory after releasing the lock. Copy the new value before taking the lock, and set ret to -EFAULT in settime()'s `__except`.
- Run: `./run posix_timer/efault.c`
- Printed:

		BUG: the next timer_gettime() hangs, expected that it returns / BUG: timer_settime() with an invalid new value = -1, Operation not permitted, expected -1, Bad address

## timer_create() accepts invalid clocks, signals and notification types

- Line 437, low, ran on Windows.
- Problem: Clocks 10 and 12 to 15 are below MAX_CLOCKS, but get_clock() returns NULL for them. timer_settime() then crashes inside with the lock held, fails with EPERM, and the next call hangs. sigev_signo and sigev_notify aren't checked at all: a large number is used as an index beyond global_sigs, and a negative one acts as an internal command of the signal thread.
- Example: timer_create() with clock 15, with signal 0, -5 or 1000, or with sigev_notify 99 returns 0. Linux: -1 with EINVAL. With clock 15, timer_settime() and timer_delete() then hang; with signal 1000, the process dies when the timer expires.
- Fix: Fail with EINVAL if get_clock (clock_id) is NULL, if sigev_notify is none of the three values, or if it is SIGEV_SIGNAL and sigev_signo isn't between 1 and `_NSIG` - 1.
- Run: `./run posix_timer/create.c`
- Printed:

		BUG: timer_create() with clock 15 = 0, No error, expected -1, Invalid argument ... then the child hangs

## With more than about 60 armed timers, each timer_settime() leaks a thread handle

- Line 405, low, ran on Windows.
- Problem: Each armed timer needs a cygthread. When the 64 of the pool are in use, cygthread::operator new makes an extra one with calloc(). When such a thread ends after cygthread::simplestub(), nobody closes its handle or frees its memory. The fix belongs into cygthread.cc.
- Example: Re-arm 100 timers 20 times: 742 more handles are open. Expected: none.
- Fix: In cygthread::simplestub(), if the function has called auto_release() (func is NULL), close h and free the cygthread before the thread ends.
- Run: `./run posix_timer/handles.c`
- Printed:

		BUG: 20 * 100 calls of timer_settime() opened 742 more handles, expected 0

## setitimer() crashes with a null or invalid pointer

- Line 565, low, ran on Windows.
- Problem: Unlike getitimer(), setitimer() reads value and writes ovalue outside of a `__try` block, so the process gets SIGSEGV. Linux returns EFAULT for invalid pointers, and takes a null pointer as new value for zero, which stops the timer.
- Example: setitimer (ITIMER_REAL, NULL, &old): SIGSEGV. Linux: returns 0 and stops the timer. With (void `*)` 16 as the new or the old value: SIGSEGV instead of -1 with EFAULT.
- Fix: Wrap the accesses in `__try` / `__except` (EFAULT), as getitimer() does, and treat value == NULL as zeros.
- Run: `./run posix_timer/setnull.c`
- Printed:

		BUG: setitimer (ITIMER_REAL, NULL, &old): the child ended with status 0xb, expected 0

## What else was checked

I read all of posix_timer.cc and its header, and the code it depends on in cygthread.cc, clock.cc, sigproc.cc, exceptions.cc, signal.cc and spawn.cc, and ran a program on Windows for every bug; three fixes (the stopped timer, the deadlock, the race in timer_settime()) were also tried with a changed DLL and worked. These suspicions were wrong: timers that expire early, wrong overrun counts, wrong absolute times with the other clocks (also CLOCK_TAI), a crash on a second timer_delete(), timers inherited over fork(), and hangs in exit() while timers run. Not reported, because comments in the file already admit them: an alarm doesn't survive exec (with a Cygwin parent), and alarm() cuts off at about 49 days. Not tested, as it would disturb others on the VM: what happens when the system clock is set or the computer sleeps while timers run.
