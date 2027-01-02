# Bugs found in winsup/cygwin/signal.cc

[README.md](../README.md) explains this.

## sigwait() in the main thread hangs on any other signal; not even SIGKILL ends the process

- Line 712, high, ran on Windows.
- Problem: If a signal that isn't in the set arrives, sigwait_common() fails with EINTR, and sigwait() just calls it again. But the handler (or Cygwin's internal one for terminating and stopping) only runs when sigwait() returns or calls call_signal_handler(), so current_sig stays set. From then on setup_handler() refuses every signal for this thread, and the process can't be ended with kill -9, Ctrl+C or Ctrl+Z.
- Example: sigwait (&{SIGUSR1}, &sig) in a single-threaded process, then kill -TERM or kill -KILL from another process. Actual: the process goes on hanging, also if SIGUSR1 comes later. Expected: it ends; with a handler, the handler runs and sigwait() goes on waiting.
- Fix: Call `_my_tls.call_signal_handler` () in the loop of sigwait() before waiting again. Tried with a changed DLL: signals, handlers and SIGTSTP/SIGCONT then work (sigwait_stop.c, sigwait_eintr.c).
- Run: `T=60 ./run signal/sigwait_term.c`
- Printed:

		BUG: SIGKILL doesn't end a process in sigwait(), expected that it does

## sigwait(), sigwaitinfo() and sigtimedwait() swallow SIGKILL and SIGSTOP if the set contains them

- Line 631, high, ran on Windows.
- Problem: SIGKILL and SIGSTOP are removed from sigwait_mask, but after waking up, the signal is looked up in the caller's original set. After sigfillset(), which is a common way to call sigwait(), SIGKILL is in that set, so it is returned like a normal signal and the process lives on. After SIGSTOP, the process isn't stopped either, but is marked as stopped.
- Example: sigfillset (&set); sigprocmask (SIG_BLOCK, &set, NULL); for (;;) sigwait (&set, &sig); in the main thread, then kill -9. Actual: sigwait() returns 9 and the process goes on. Expected: the process ends.
- Fix: Compare the signal with a local copy of the set from which SIGKILL and SIGSTOP have been removed. The fix of the sigwait() loop is needed, too, or the process hangs instead.
- Run: `T=60 ./run signal/sigwait_kill.c`
- Printed:

		BUG: SIGKILL didn't end the process, instead sigwait() returned signal 9 (SIGKILL is 9)

## A blocked signal kills the process if it arrives just when sigtimedwait() times out

- Line 662, high, ran on Windows.
- Problem: sigpacket::process() in exceptions.cc (line 1683) first sees that the thread waits for the signal, then checks sigwait_mask again under the lock. If sigtimedwait() has timed out in between and set the mask to 0, process() goes on as if the signal weren't blocked: it runs the handler, ignores the signal (SIGCHLD gets lost), or ends the process. A nonblocking read() on a signalfd uses the same code with a timeout of 0, so event loops are affected.
- Example: SIGUSR1 is blocked, a loop calls sigtimedwait() with a timeout of 0, and another process sends SIGUSR1 repeatedly. Actual: SIGUSR1 kills the process after 70 to 1400 signals; with poll() and a nonblocking signalfd (signalfd_race.c) after 1000 to 7000. Expected: the signal stays pending.
- Fix: In sigpacket::process() in exceptions.cc, if issig_wait is set but sigwait_mask is 0 by now, return -1 (leave the signal pending) instead of falling through. With that, about 200000 signals did no harm.
- Also in: exceptions.cc
- Run: `T=60 ./run signal/sigtimedwait_race.c`
- Printed:

		BUG: the blocked SIGUSR1 killed the process that uses sigtimedwait(): signal 30, after 70 signals

## After sigwaitinfo() fails with EINTR, a blocked signal crashes the process or runs its handler

- Line 632, high, ran on Windows.
- Problem: The EINTR branch of sigwait_common() doesn't reset `_my_tls.sigwait_mask`. So Cygwin believes that the thread still waits for these signals, and delivers the next one although it is blocked. It then calls the handler, or, if there is none, address 0 (SIG_DFL) or 1 (SIG_IGN). The same mask also stays set while the cleanup handlers of a cancelled thread run.
- Example: Block SIGUSR1 and call sigwaitinfo (&{SIGUSR1}, NULL), which SIGALRM with a handler interrupts. Then SIGUSR1 arrives. Actual: SIGSEGV. Expected: SIGUSR1 stays pending.
- Fix: Set `_my_tls.sigwait_mask` = 0 under `_my_tls.lock()` in the EINTR branch, and before the thread cancels itself.
- Run: `./run signal/sigwaitinfo_stale.c`
- Printed:

		BUG: child ended with status 0xb, signal 11, expected 0

## sigaltstack (&new, &old) returns the new stack in old instead of the previous one

- Line 795, high, ran on Windows.
- Problem: The function first stores the new stack in me.altstack, and then copies me.altstack to oss. So programs that save the previous stack and restore it later "restore" their own stack, which they usually free afterwards. Later signals with SA_ONSTACK then run on freed memory.
- Example: sigaltstack (&a, NULL); sigaltstack (&b, &old); Actual: old.ss_sp is b. Expected: a.
- Fix: Make a copy of me.altstack, with ss_flags computed, before looking at ss, and copy that to oss at the end.
- Run: `./run signal/sigaltstack.c`
- Printed:

		BUG: sigaltstack (&b, &old) = 0, old is b (the new one), expected a

## signal() keeps SA_RESETHAND and other flags of an earlier sigaction(), even across exec()

- Line 50, medium, ran on Windows.
- Problem: signal() only changes SA_RESTART and SA_SIGINFO, so SA_RESETHAND, SA_ONSTACK and SA_NOCLDSTOP of an earlier sigaction() stay in effect. signal_fixup_after_exec() in sigproc.cc (line 155) doesn't clear them either, so they come from the program that started this one. Then a handler set with signal() is only called once, and the second signal kills the process.
- Example: sigaction (SIGUSR1, {handler, SA_RESETHAND}), then, in the same program or after exec(), signal (SIGUSR1, handler); raise (SIGUSR1); raise (SIGUSR1). Actual: the second raise() kills the process. Expected: two calls of the handler.
- Fix: In signal(), set sa_flags to SA_RESTART, or to `_SA_NORESTART` alone if that was set, and clear PID_NOCLDSTOP for SIGCHLD. In signal_fixup_after_exec(), set sa_flags to 0, except for SIGSTOP, which must keep those from sigalloc().
- Also in: sigproc.cc
- Run: `./run signal/signal_flags.c`
- Printed:

		BUG: signal() in a new program after exec: the second SIGUSR1 killed the process, expected 2 calls of the handler

## SIGSTOP or Ctrl+Z, then SIGCONT, ends nanosleep(), sleep(), pause() and sigsuspend()

- Line 136, medium, ran on Windows. The list has it at winsup/cygwin/exceptions.cc:880, because [that file](../exceptions/bugs.md) has the same bug.
- Problem: cygwait() with cw_sig_eintr reports every signal to its caller, also one that only stops the process. So these functions return as if a handler had run. On Linux and in POSIX, only a handler interrupts them; GNU sleep even starts its whole time again after Ctrl+Z and fg, because it repeats nanosleep() after EINTR.
- Example: sleep (3) in a child, SIGTSTP after 1 s, SIGCONT 0.3 s later. Actual: sleep() returns 2 after 1.3 s, and pause() returns -1 with EINTR. Expected: both go on waiting.
- Fix: In cygwait() (cygwait.cc), if `_my_tls.func` is sig_handle_tty_stop, call call_signal_handler() and go on waiting, also with cw_sig_eintr. Tried: all four functions then go on.
- Run: `T=60 ./run signal/stop_eintr.c`
- Printed:

		BUG: sleep (3) returned 2, errno 0 after 1.3 s, because of SIGTSTP and SIGCONT (stopped: 1), expected to go on waiting

## sigtimedwait() with an empty set never times out

- Line 654, medium, ran on Windows.
- Problem: After the timeout, sigwait_mask == 0 is taken as the sign that a signal is just being delivered, and the code then waits without a limit. But the mask is also 0 if the set is empty or only contains SIGKILL and SIGSTOP.
- Example: sigemptyset (&set); sigtimedwait (&set, NULL, &{0.2 s}). Actual: it waits forever. Expected: -1 with EAGAIN after 0.2 s.
- Fix: Only wait again if the set without SIGKILL and SIGSTOP isn't empty.
- Run: `./run signal/sigtimedwait_empty.c`
- Printed:

		BUG: sigtimedwait (empty set, 0.2 s) still waits after 5 s, expected EAGAIN

## nanosleep(), clock_nanosleep() and sigtimedwait() with a huge tv_sec return at once

- Line 97, medium, ran on Windows.
- Problem: tv_sec * NS100PERSEC overflows above about 9.2e11 seconds. With LONG_MAX, which programs use for "forever" (e.g. Rust's sleep with Duration::MAX), the result is a time that has already passed. So the program doesn't sleep at all, and a loop around it uses a whole CPU.
- Example: nanosleep (&{LONG_MAX, 999999999}, NULL). Actual: 0 at once. Expected: it sleeps until a signal comes.
- Fix: Limit tv_sec before multiplying, e.g. to 800000000000, here and in sigtimedwait() (line 693).
- Also in: thread.cc, posix_timer.cc, timerfd.cc
- Run: `T=60 ./run signal/nanosleep_long.c`
- Printed:

		BUG: nanosleep (9223372036854775807 s) returned 0, errno 0 (-) after 0.0 s, expected EINTR after 1 s

## sigaction() with SIG_IGN stops a periodic timer's signals for good

- Line 460, medium, ran on Windows. The list has it at winsup/cygwin/posix_timer.cc:171, because [that file](../posix_timer/bugs.md) has the same bug.
- Problem: sig_clear() removes a pending signal of a timer from the queue, but doesn't call disarm_overrun_event() for its timer. So the timer believes that its signal is still queued, and never sends one again until the next timer_settime().
- Example: A timer with an interval of 50 ms sends SIGUSR1, which is blocked. Then sigaction() with SIG_IGN, sigaction() with a handler, unblock. Actual: no signal in 2 s. Expected: the signals go on, as on Linux.
- Fix: In pending_signals::clear (int, bool) in sigproc.cc, call disarm_overrun_event() of the timer for each removed signal with si_code SI_TIMER.
- Also in: sigproc.cc
- Run: `./run signal/timer_ignored.c`
- Printed:

		BUG: 0 signals in about 2 s from a timer with an interval of 50 ms, expected about 40

## When a group leader exits, only the first of its stopped children gets SIGCONT

- Line 271, medium, ran on Windows.
- Problem: do_exit() calls kill_pgrp() with si_signo = -SIGHUP, which means "SIGHUP and SIGCONT, only to stopped processes". But `_pinfo::kill()` makes si_signo positive in the caller's siginfo_t. So all processes after the first one only get SIGHUP, and the stopped ones among them stay stopped forever with a pending SIGHUP.
- Example: A process group leader with 3 stopped children exits. Actual: 2 of them stay there, stopped. Expected: all get SIGHUP and SIGCONT, and end.
- Fix: Let `_pinfo::kill()` work on a copy of the siginfo_t.
- Run: `./run signal/orphan.c`
- Printed:

		BUG: 2 of 3 stopped processes are still there after their group leader has ended, expected 0

## kill() of a process group fails with ESRCH if its only processes are zombies

- Line 369, medium, ran on Windows.
- Problem: kill_pgrp() only looks at processes that are still running. A child that has ended but hasn't been waited for still belongs to its group on Linux and in POSIX. kill() with the plain process ID handles that correctly, but kill (-pgid, sig) and killpg() don't, so they fail if the child happens to end just before.
- Example: A child calls setpgid (0, 0) and exits; the parent calls kill (-pid, SIGTERM) before waitpid(). Actual: -1 with ESRCH. Expected: 0.
- Fix: If nothing was found, also look for zombies of that group among the process's own children (chld_procs in sigproc.cc), and return 0 if there is one. winpids doesn't list zombies, so changing the check in line 369 isn't enough.
- Run: `./run signal/kill_group.c`
- Printed:

		BUG: kill (-pid of a zombie, SIGTERM) returned -1, errno 3, expected 0

## kill() of a group or of -1 fails if only one of the processes can't be signalled

- Line 382, medium, ran on Windows.
- Problem: kill_pgrp() returns -1 as soon as sending to any process fails. POSIX and Linux report success if at least one process could be signalled.
- Example: kill (-1, SIGURG) as a normal user while an elevated process (or a service of another account) runs in the same Cygwin. Actual: -1, although the other processes got the signal. Expected: 0.
- Fix: Count the processes that could be signalled, and only return -1 if there is none.
- Run: `./run signal/perm.c >/dev/null; (ADMIN=1 T=30 ./run -c './perm server' >/dev/null &); sleep 6; ./run -c ./perm`
- Printed:

		BUG: kill (-1, SIGURG) returned -1, errno 13; the child got 1 signals, expected 0, as it could signal some processes

## kill() and sigqueue() without permission set errno to EACCES instead of EPERM

- Line 275, medium, ran on Windows. The list has it at winsup/cygwin/sigproc.cc:677, because [that file](../sigproc/bugs.md) has the same bug.
- Problem: If OpenProcess() fails in sig_send() (sigproc.cc, line 677), `__seterrno()` turns ERROR_ACCESS_DENIED into EACCES. POSIX and Linux require EPERM, and EACCES isn't among the errors of kill(). So programs that check for EPERM take the wrong branch.
- Example: kill (pid of an elevated process, SIGURG) as a normal user. Actual: errno is EACCES ("Permission denied"). Expected: EPERM.
- Fix: In sig_send() in sigproc.cc, set errno to EPERM if OpenProcess() fails with ERROR_ACCESS_DENIED.
- Also in: sigproc.cc
- Run: `./run signal/perm.c >/dev/null; (ADMIN=1 T=30 ./run -c './perm server' >/dev/null &); sleep 6; ./run -c ./perm`
- Printed:

		BUG: kill (658, SIGURG), which is not allowed, returned -1, errno 13 (Permission denied), expected EPERM (1)

## sigqueue() returns 1 instead of -1 if sending fails

- Line 748, medium, ran on Windows.
- Problem: sigqueue() returns the result of sig_send() directly, which is 1 for most errors. So a program that checks for -1 or < 0 doesn't notice that the signal wasn't sent. It also fails for a zombie, where Linux returns 0.
- Example: sigqueue() to a process without permission, to a zombie, or to a child whose queue is full. Actual: 1. Expected: -1 (0 for the zombie).
- Fix: Return dest->kill (si), which returns -1 for errors and 0 for zombies.
- Run: `T=60 ./run signal/sigqueue_full.c`
- Printed:

		BUG: after 1365 signals to a child, sigqueue() returned 1, errno 13 after 1.6 s, expected -1, EAGAIN (11) at once

## sigqueue() to itself blocks for 60 s if 1024 signals are pending, then fails with ENOSYS

- Line 748, medium, ran on Windows. The list has it at winsup/cygwin/sigproc.cc:1493, because [that file](../sigproc/bugs.md) has the same bug.
- Problem: If the queue of pending signals is full, the signal thread stops reading new ones, and sig_send() waits 60 s for a confirmation (sigproc.cc, line 850). For another process, sig_send() tries for over 1 s and then sets errno from an old, unrelated Windows error. POSIX and Linux require EAGAIN at once.
- Example: SIGRTMIN is blocked; call sigqueue (getpid (), SIGRTMIN, v) 1025 times. Actual: the last call takes 60 s and fails with errno 88 (ENOSYS). Expected: -1 with EAGAIN at once.
- Fix: In sig_send() in sigproc.cc, fail with EAGAIN for SI_QUEUE signals if the process's own queue is full (queue_left and the pipe, as for `__SIGFLUSH)`, and also if the pipe of another process stays full.
- Also in: sigproc.cc
- Run: `T=100 ./run signal/sigqueue_full.c self`
- Printed:

		BUG: after 1024 signals to itself, sigqueue() returned -1, errno 88 after 60.0 s, expected -1, EAGAIN (11) at once

## kill (0, sig) skips processes of the group that have another controlling terminal

- Line 373, medium, ran on Windows.
- Problem: For pid 0, kill_pgrp() also compares ctty, which Cygwin keeps for each process. If the session leader opens a terminal after fork(), its children still have none. So kill (0, sig) doesn't reach them, although they are in the same process group, while kill (-getpgrp (), sig) does.
- Example: setsid(), fork() a child, open a pty in the parent, kill (0, SIGUSR1). Actual: the child gets nothing. Expected: both get SIGUSR1.
- Fix: Remove the comparison of ctty. Comparing pgid is enough.
- Run: `./run signal/kill0_ctty.c`
- Printed:

		BUG: kill (0, SIGUSR1): the caller got 1 signals, its child in the same group 0, expected 1 and 1

## signal (sig, SIG_IGN) doesn't discard a pending signal

- Line 56, medium, ran on Windows.
- Problem: sigaction() removes pending signals when they get ignored, signal() doesn't. So a blocked signal survives being ignored, and a handler that is set later still gets it. Both functions also keep pending SIGURG, SIGWINCH, SIGIO and SIGCONT if the action becomes SIG_DFL, which ignores them; only SIGCHLD is handled there.
- Example: Block SIGUSR1, raise (SIGUSR1), signal (SIGUSR1, SIG_IGN), signal (SIGUSR1, handler), sigpending(). Actual: SIGUSR1 is still pending. Expected: it is gone.
- Fix: Call sig_clear (sig, true) in signal(), too, and in both functions for every signal whose default action is to ignore it, if the action becomes SIG_DFL.
- Run: `./run signal/signal_ign_pending.c`
- Printed:

		BUG: after signal (SIGUSR1, SIG_IGN), SIGUSR1 pending: 1, expected 0

## A handler called from sigsuspend() runs with the old signal mask, not with that of sigsuspend()

- Line 558, medium, ran on Windows. The list has it at winsup/cygwin/exceptions.cc:1417, because [that file](../exceptions/bugs.md) has the same bug.
- Problem: set_process_mask_delta() in exceptions.cc (line 1417) computes the handler's mask from the mask before sigsuspend(). Per POSIX and on Linux, it is the mask given to sigsuspend() plus sa_mask. So signals that sigsuspend() has unblocked are blocked in the handler, and it hangs if it waits for one. Signals that only sigsuspend() blocks can interrupt the handler.
- Example: Block SIGUSR1 and SIGUSR2, call sigsuspend() with an empty set, and send SIGUSR2 in the handler of SIGUSR1. Actual: SIGUSR2 is blocked there. Expected: its handler runs at once. pause() is not affected.
- Fix: In set_process_mask_delta() in exceptions.cc, compute newmask from `_my_tls.sigmask`, and only return oldmask for restoring it.
- Also in: exceptions.cc
- Run: `./run signal/sigsuspend_mask.c`
- Printed:

		BUG: SIGUSR2 is blocked in a handler called from sigsuspend (empty set), its handler was called 0 times there, expected 1

## abort() leaves all other signals blocked if the SIGABRT handler uses longjmp()

- Line 411, medium, ran on Windows.
- Problem: abort() blocks every signal except SIGABRT, instead of only unblocking SIGABRT. So no other signal arrives in the handler, e.g. SIGALRM as a watchdog. If the handler leaves with longjmp(), as test frameworks and interpreters do, SIGINT, SIGTERM and SIGCHLD stay blocked for the rest of the program.
- Example: signal (SIGABRT, handler that calls longjmp()); abort (); then query the mask. Actual: 28 other signals are blocked. Expected: none of them, as on Linux.
- Fix: Start from `_my_tls.sigmask` instead of sigfillset(), and only remove SIGABRT.
- Run: `./run signal/abort_mask.c`
- Printed:

		BUG: 28 signals other than SIGABRT are blocked in the handler of abort(), and 28 after longjmp(), e.g. SIGINT: 1, expected 0

## sigprocmask (how, &m, &m) uses the old mask as the new one

- Line 226, medium, ran on Windows.
- Problem: handle_sigprocmask() writes `*oldset` before it reads `*set`. If both are the same variable, SIG_SETMASK and SIG_BLOCK do nothing, and SIG_UNBLOCK unblocks every blocked signal. The Linux kernel reads the new mask first, so this works there. POSIX declares the pointers restrict, but newlib's header doesn't. pthread_sigmask() uses the same function.
- Example: m = {SIGUSR1}; sigprocmask (SIG_SETMASK, &m, &m). Actual: SIGUSR1 isn't blocked. Expected: it is blocked, and m has the old mask.
- Fix: Copy `*set` to a local variable before writing `*oldset`.
- Run: `./run signal/sigprocmask_same.c`
- Printed:

		BUG: after sigprocmask (SIG_SETMASK, &m, &m), SIGUSR1 is not blocked, expected blocked

## sigwaitinfo() with an invalid info pointer hangs, and the process can't be killed

- Line 643, medium, ran on Windows.
- Problem: The siginfo_t is copied to the program while `_my_tls.lock()` is held. If the pointer is invalid, the `__except` block returns EFAULT without unlocking. Then the thread waits forever for its own lock when it leaves the function, and the signal thread does the same, so not even SIGKILL works.
- Example: sigwaitinfo (&set, (siginfo_t `*)` 8) with a pending signal. Actual: it hangs and can't be killed. Expected: -1 with EFAULT.
- Fix: Copy infodata to a local variable under the lock, and to `*info` after unlocking.
- Run: `./run signal/sigwaitinfo_efault.c`
- Printed:

		BUG: sigwaitinfo() with an invalid info pointer hangs, expected EFAULT

## After SS_DISABLE, sigaltstack() doesn't report SS_DISABLE, so restoring that state fails with ENOMEM

- Line 769, medium, ran on Windows.
- Problem: Disabling the stack sets ss_flags to 0 instead of SS_DISABLE. So sigaltstack (NULL, &old) then returns {NULL, 0, 0}, and programs that check for SS_DISABLE think that there is a stack. sigaltstack (&old, NULL) fails because of the size 0, and the stack that should go away stays in use.
- Example: Set a stack, disable it with SS_DISABLE, get old, set a stack, then sigaltstack (&old, NULL). Actual: -1 with ENOMEM. Expected: 0, and no stack in use. (It works if no stack was ever set.)
- Fix: Set me.altstack.ss_flags to SS_DISABLE there, as `_cygtls::init_thread()` does.
- Run: `./run signal/sigaltstack_misc.c`
- Printed:

		BUG: restoring it returned -1 (Cannot allocate memory), the stack is still in use, expected 0 and not in use

## Taking the pending signal of a deleted timer writes to freed memory

- Line 640, low, ran on Windows. The list has it at winsup/cygwin/posix_timer.cc:544, because [that file](../posix_timer/bugs.md) has the same bug.
- Problem: The pending signal contains a pointer to the timer_tracker, and timer_delete() frees that without removing the signal. sigwait_common() and `_cygtls::call_signal_handler()` (exceptions.cc, line 1844) then lock and change the freed memory. If something else has got it, that data is damaged, or the lock in it never becomes free.
- Example: Block SIGUSR1, let a timer expire, timer_delete(), then sigwaitinfo(). Actual: 8 bytes of the freed block change after it was allocated again from the process heap. Expected: none.
- Fix: Let timer_delete() in posix_timer.cc remove the timer's pending signals from the queue before it frees the timer.
- Also in: exceptions.cc
- Run: `./run signal/timer_deleted.c`
- Printed:

		BUG: sigwaitinfo() returned 30 and changed 8 of 144 bytes of the freed memory (after 144 allocations), expected 0

## sigaction() adds the signal itself to the sa_mask that it returns later

- Line 458, low, ran on Windows.
- Problem: Without SA_NODEFER, the signal is stored in gs.sa_mask, and the next sigaction() returns that mask. So a program that gets the action, adds SA_NODEFER and sets it again still has the signal blocked in its handler. In addition, line 475 copies oa before line 476 removes the internal flags, so sa_flags contains 0x8000 after siginterrupt (sig, 1).
- Example: sigaction (SIGUSR1, NULL, &old); old.sa_flags = SA_NODEFER; sigaction (SIGUSR1, &old, NULL); then raise() in the handler. Actual: the handler isn't called again from within. Expected: it is.
- Fix: Leave sa_mask as it is, and add the signal to deltamask in `_cygtls::interrupt_setup()` (exceptions.cc) if SA_NODEFER isn't set. Swap lines 475 and 476.
- Run: `./run signal/sigaction_old.c`
- Printed:

		BUG: after adding SA_NODEFER to it, the handler was called 1 levels deep, expected 2

## sigaltstack() in a handler on the alternate stack succeeds instead of failing with EPERM

- Line 760, low, ran on Windows.
- Problem: The check for EPERM looks for SS_ONSTACK in me.altstack.ss_flags, but nothing ever sets that; only the copy for oss gets it. So a program can change or disable the stack on which it is running.
- Example: sigaltstack (&b, NULL) in a handler with SA_ONSTACK. Actual: 0. Expected: -1 with EPERM.
- Fix: Compare the address of a local variable with the stack before changing it, as is done for oss.
- Run: `./run signal/sigaltstack_misc.c`
- Printed:

		BUG: sigaltstack() in a handler on the alternate stack returned 0, errno 0, expected -1, EPERM (1)

## sigaltstack() with an invalid pointer returns 14 instead of -1

- Line 811, low, ran on Windows.
- Problem: The `__except` block returns EFAULT itself. errno is right, but a program that checks for -1 takes the call as successful.
- Example: sigaltstack ((stack_t `*)` 8, NULL). Actual: 14. Expected: -1 with EFAULT.
- Fix: Return -1 there.
- Run: `./run signal/sigaltstack_misc.c`
- Printed:

		BUG: sigaltstack() with an invalid pointer returned 14, errno 14, expected -1, EFAULT (14)

## kill (pid, 0) returns 0 for a process that may not be signalled

- Line 273, low, ran on Windows.
- Problem: For signal 0, `_pinfo::kill()` only checks that the process exists. Linux and POSIX do all error checking, also for permission, so kill (pid, 0) fails with EPERM if a real signal would.
- Example: kill (pid of an elevated process, 0) as a normal user. Actual: 0. Expected: -1 with EPERM.
- Fix: For signal 0 and another process, try OpenProcess (PROCESS_DUP_HANDLE) as sig_send() does, and fail with EPERM if access is denied.
- Run: `./run signal/perm.c >/dev/null; (ADMIN=1 T=30 ./run -c './perm server' >/dev/null &); sleep 6; ./run -c ./perm`
- Printed:

		BUG: kill (658, 0) returned 0, errno 0, expected EPERM

## sigpause() (XSI version) with an invalid signal waits instead of failing with EINVAL

- Line 577, low, ran on Windows.
- Problem: `__xpg_sigpause()` ignores the result of sigdelset(). So with an invalid signal number, it waits with the unchanged mask, possibly forever.
- Example: sigpause (1000), compiled with `_XOPEN_SOURCE` or `_GNU_SOURCE`. Actual: it waits until some signal comes. Expected: -1 with EINVAL at once.
- Fix: Return -1 if sigdelset() fails.
- Run: `./run signal/sigpause_invalid.c`
- Printed:

		BUG: sigpause (1000) returned -1, errno 4, only after SIGALRM, expected EINVAL (22) at once

## clock_nanosleep() accepts clocks that don't exist, and then uses an uninitialized time

- Line 92, low, ran on Windows.
- Problem: Only clock IDs of 16 and above are refused, but 10 and 12 to 15 don't exist either. With TIMER_ABSTIME, clock_gettime() fails for them and leaves tp uninitialized, so the function returns at once or sleeps for a random time.
- Example: clock_nanosleep (12, 0, &{1 s}, NULL). Actual: it sleeps for 1 s and returns 0. Expected: EINVAL, as clock_gettime (12) says.
- Fix: Return EINVAL if get_clock (clk_id) is NULL.
- Run: `./run signal/clock_invalid.c`
- Printed:

		BUG: clock_nanosleep (12, 0, 1 s) returned 0, clock_gettime: 22, expected EINVAL (22)

## kill (INT_MIN, sig) signals every process, and killpg (-pid, sig) signals the process pid

- Line 343, low, ran on Windows.
- Problem: -INT_MIN is INT_MIN again, and kill_pgrp() treats any negative number like -1, i.e. all processes. killpg() negates its argument without a check, so a negative group becomes a process ID. Linux returns ESRCH and glibc returns EINVAL. (POSIX leaves killpg() with such values undefined.)
- Example: kill (INT_MIN, 0). Actual: 0, so a real signal would go to all processes. Expected: -1 with ESRCH. killpg (-getpid (), 0): 0, expected -1 with EINVAL.
- Fix: Return ESRCH for INT_MIN in kill0(), and EINVAL for a negative group in killpg().
- Run: `./run signal/kill_group.c`
- Printed:

		BUG: kill (INT_MIN, 0) returned 0, errno 0, expected ESRCH

## What else was checked

I read all of signal.cc and what it uses in exceptions.cc, sigproc.cc, cygwait.cc, posix_timer.cc, cygheap.cc and pinfo.cc; the fork hasn't changed signal.cc, it is the same in upstream's main of today, and every bug was shown with the unchanged DLL, with test programs that print ok on Linux (perm.c and timer_deleted.c ran only on Windows). Most of the proposed fixes worked in a changed DLL; not tried were those for kill() of zombie groups, kill (pid, 0), a full signal queue, timer_delete(), and sig_clear() for default-ignored signals other than SIGCHLD. Wrong suspicions: sigaltstack() does report SS_DISABLE as long as no stack was ever set, abort() doesn't hang while another thread is in getchar(), sigqueue() handles process IDs of 0 and below correctly, and a setitimer() timer whose pending signal is ignored stops on Linux, too. I left out that abort() flushes stdio after a handler has returned, which might block on a full pipe, because POSIX allows flushing there and I didn't test it.
