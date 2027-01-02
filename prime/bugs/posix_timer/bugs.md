# Bugs found in winsup/cygwin/posix_timer.cc

[README.md](../README.md) explains this.

## timer_settime() hangs if two threads re-arm the same timer at the same time

- Line 35, medium, ran on Windows.
- Problem: cancel() sets cancel_evt, releases srwlock, and then waits for sync_thr. Between the last two, another thread can run all of timer_settime(): it resets both events and starts a new timer thread. The first caller then waits for that new timer thread, which only ends when the timer expires once, or never with an interval.
- Example: Two threads call timer_settime (t, 0, 1000 s) on one timer at the same time, in rounds. After 40 to 1100 calls, one of them doesn't return. Linux does 6 million such calls without a problem. alarm() and setitimer() use the same code.
- Fix: Hold a second SRWLOCK during the whole of settime(), and in the destructor, so that only one thread at a time cancels and re-arms. With such a DLL, 2 * 338970 calls went through without a hang.
- Run: `T=100 ./run posix_timer/tworearm.c`
- Printed:

		BUG: after 72 and 71 calls, a timer_settime() hangs for 3 s, expected that it returns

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
