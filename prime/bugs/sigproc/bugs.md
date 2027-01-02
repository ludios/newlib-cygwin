# Bugs found in winsup/cygwin/sigproc.cc

[README.md](../README.md) explains this.

## A blocked pending signal with an SA_SIGINFO handler holds back all later signals

- Line 1648, high, ran on Windows.
- Problem: wait_sig() stops going through its queue at the first signal that it can't deliver, if that is a real-time signal or has an SA_SIGINFO handler. It doesn't distinguish a signal that the program blocks from one that only has to wait a moment. So signals that aren't blocked, even SIGTERM and SIGINT, don't arrive until the program unblocks the first one.
- Example: Block SIGUSR1, whose handler was set with SA_SIGINFO, kill (getpid (), SIGUSR1), then kill (getpid (), SIGTERM), which isn't blocked: the handler of SIGTERM never runs, expected at once. The same happens with SIGRTMIN blocked and SIGRTMIN+1 not blocked.
- Fix: Don't break out of the loop. Go on with the queue, and only skip later packets with the same signal number (and the same target thread) as one that couldn't be delivered.
- Run: `./run sigproc/blockedfirst.c`
- Printed:

		BUG: SIGUSR1 with SA_SIGINFO is blocked and pending: 2 s after kill (getpid (), 15), its handler has not run (expected: has)

## waitpid() misses a signal that arrives just before it waits; even SIGKILL fails then

- Line 308, high, ran on Windows.
- Problem: Whoever arms a signal for a thread sets current_sig and then wakes all waiters with PROC_CLEARWAIT, but wait4() waits without looking at signals. If that happens after wait4() was entered and before PROC_WAIT has put the thread into the list, nobody wakes it. The handler doesn't run until the child ends, and until then no other signal gets through to the main thread, not even SIGKILL, because current_sig stays set.
- Example: One thread calls waitpid() for a child that runs long, while another one sends SIGUSR1 to it at the same moment, in a loop. After some 10,000 to 150,000 rounds (always within 20 s), the handler doesn't run and waitpid() doesn't return EINTR. With a Sleep() in the window (changed DLL), kill -9 had no effect until the child ended.
- Fix: In PROC_WAIT, set clearing = `!!_my_tls.current_sig` instead of false, after linking the waiter and under the lock. Tried: 3 runs of 20 s were ok, and also the run with the Sleep().
- Run: `T=60 ./run sigproc/waitrace.c`
- Printed:

		BUG: round 71355: 3 s after pthread_kill(), the handler hasn't run, as waitpid() is still waiting

## A signal that arrives during fork() stays blocked in the child forever

- Line 1629, high, ran on Windows.
- Problem: fork() sends `__SIGHOLD` so that no signals are handled meanwhile, but in wait_sig() each normal signal falls through to the case `__SIGNOHOLD`, which ends the hold. So a signal gets armed in the forking thread, and the child copies `_cygtls::deltamask` with the signal's sa_mask. `_cygtls::fixup_after_fork()` clears current_sig, but not deltamask, so these signals count as blocked in the child, although its signal mask is empty.
- Example: A process gets SIGUSR1 (with a handler) about every 15 ms and calls fork() in a loop. In some of the children, kill (getpid (), SIGUSR1) never runs the handler, expected: always.
- Fix: Set deltamask = 0 in `_cygtls::fixup_after_fork()` (cygtls.cc), and let normal signals skip `sig_held = false`. Each of the two alone made 150 of 150 children ok; with the second one, a SIGCHLD that arrives during the hold still needs its PROC_CLEARWAIT at `__SIGNOHOLD`, and system() must send `__SIGNOHOLD` if it fails early.
- Run: `T=60 ./run sigproc/forksig.c`
- Printed:

		BUG: in 5 of 10 children, SIGUSR1 doesn't arrive (expected 0); fork() failed 0 times; the parent got 659 signals

## kill() succeeds, but the signal, even SIGKILL, is lost if the process is in exec()

- Line 1640, high, ran on Windows.
- Problem: If a signal arrives after execve() was entered and before the new process takes over, wait_sig() takes it from the queue and arms it in the main thread. But that thread is busy in child_info_spawn::worker() and never looks at current_sig again before the old process ends. The new program just runs on.
- Example: In bash, `sleep 2 & kill $!`: 6 of 1781 survived. In C, fork(), exec() in the child, and kill (child, SIGTERM) 0 to 3 ms later: about 1 in 10 children survives, expected none. SIGKILL gets lost in the same way.
- Fix: In spawn.cc, after CreateProcess has succeeded for `_P_OVERLAY` and hExeced is set, pass on a signal that is armed: if `_my_tls.current_sig` is set and its default action is to terminate, TerminateProcess (pi.hProcess, sigExeced = current_sig). With that, 0 of 515 got lost.
- Run: `T=60 ./run sigproc/killexec.c`
- Printed:

		BUG: of 29 processes that got SIGTERM during exec(), 5 were still there after 3 s, 0 ended with another status; kill() failed 0 times (expected 0, 0, 0)

## A signal pending for one thread swallows the same signal for other threads

- Line 1444, high, ran on Windows.
- Problem: pending_signals::add() drops a standard signal if one with the same number is already in the queue, without comparing the target threads (sigtls). On Linux, each thread and the process have pending signals of their own. So pthread_kill() and kill() return 0, but the signal is lost.
- Example: Thread A blocks SIGUSR1 and gets one with pthread_kill(). After that, pthread_kill (B, SIGUSR1) and kill (getpid (), SIGUSR1) never run the handler, although B and the main thread don't block it.
- Fix: Only drop the packet if q->sigtls == pack.sigtls, too. Tried, and the program prints ok.
- Run: `./run sigproc/threadpending.c`
- Printed:

		BUG: pthread_kill() to a thread that doesn't block SIGUSR1 returns 0, handler ran 0 times within 2 s (expected 1)

## waitpid (-PGID) always fails with ECHILD

- Line 288, high, ran on Windows.
- Problem: PROC_WAIT first checks with mychild() whether the pid is a child, except for -1 and 0. For waitpid (-PGID) it compares the negative number with the pids of the children, which never matches. stopped_or_terminated() could handle process groups, but is never reached.
- Example: fork(), setpgid (pid, pid), waitpid (-pid, &st, 0) returns -1 with ECHILD, expected: pid and its status.
- Fix: Call mychild() only if wval->pid > 0. Tried, and the program prints ok.
- Run: `./run sigproc/waitpgrp.c`
- Printed:

		BUG: waitpid (-739) returns -1, status ffffffff, No child processes (expected 739, status 700)

## With 1024 blocked signals pending, a process uses 100% CPU and ignores SIGKILL

- Line 1493, medium, ran on Windows.
- Problem: When the queue is full, wait_sig() doesn't read its pipe anymore and loops without a pause. So no further signal arrives, not even SIGKILL or SIGCHLD, and sigpending() or kill() on itself wait for 60 s. Once the pipe is full, too, senders get a wrong error after about 1.6 s: sig_send() returns 1, which sigqueue() passes on, and errno comes from a stale Windows error.
- Example: A process blocks SIGRTMIN and gets 1500 of them with sigqueue(). Actual: its signal thread uses a whole CPU, sigqueue() #1365 returns 1 with EACCES, and kill (pid, SIGKILL) fails with EACCES and doesn't end it. On Linux, sigqueue() returns -1 with EAGAIN at once, and SIGKILL works. If the process sends them to itself, sigqueue() #1024 returns -1 with ENOSYS after 60 s.
- Fix: Always read the pipe, keep some slots of sigs[] for standard signals and SIGKILL, and drop what doesn't fit. Let sig_send() return -1 with EAGAIN if the queue or the pipe is full.
- Run: `T=60 ./run sigproc/queuefull.c`
- Printed:

		BUG: 3 s after SIGKILL, waitpid (child, WNOHANG) returns 0, status ffffffff (expected 161, status 9)

## waitpid() hangs with WCONTINUED, and with WUNTRACED if SA_NOCLDSTOP is set

- Line 338, medium, ran on Windows.
- Problem: Waiters are only checked when a SIGCHLD comes through wait_sig(), but proc_waiter() in pinfo.cc sends none when a child continues, nor when it stops and SA_NOCLDSTOP is set. So nobody runs checkstate() for a thread that already waits. On Linux, SA_NOCLDSTOP only suppresses the signal, not the wakeup, and a continued child also sends SIGCHLD.
- Example: The parent waits in waitpid (pid, &st, WCONTINUED), and the stopped child gets SIGCONT: waitpid() doesn't return until something else wakes it up, e.g. an alarm. The same with sigaction (SIGCHLD, SA_NOCLDSTOP), waitpid (pid, &st, WUNTRACED) and SIGSTOP.
- Fix: In proc_waiter() (pinfo.cc), replace the two `continue` for stopped and continued children by something that also runs proc_subproc (PROC_CLEARWAIT, 0), and send SIGCHLD with CLD_CONTINUED unless SA_NOCLDSTOP is set.
- Run: `./run sigproc/waitcont.c`
- Printed:

		BUG: waitpid (child, WCONTINUED), when the child continues after 0.5 s, returns 520, status ffff after 4.0 s (expected 520, status ffff after 0.5 s; an alarm came after 4 s)

## waitpid() waits although no child can match, as long as other children exist

- Line 1261, medium, ran on Windows.
- Problem: If no child has ended, checkstate() returns -1 as soon as there are any children, without checking whether one of them matches the wanted pid or process group. So waitpid() waits for a child that can't come, where Linux fails with ECHILD. That also happens if another thread has waited for that child meanwhile.
- Example: The only child is in another process group: waitpid (0, &st, 0) hangs, and with WNOHANG it returns 0, expected -1 with ECHILD in both cases. Or one thread waits for a certain pid and another thread gets that child with waitpid (-1): the first one hangs while there is another child.
- Fix: Move the check for a match (might_match) out of stopped_or_terminated() into a function of its own, and let checkstate() return -1 only if at least one child matches.
- Run: `./run sigproc/waitnone.c`
- Printed:

		BUG: waitpid (0) without a child in this process group returns -1, Interrupted system call after 3.0 s (expected -1, ECHILD at once; an alarm came after 3 s)

## sigpending() and poll() on a signalfd don't work with real-time signals

- Line 1576, medium, ran on Windows.
- Problem: The cases `__SIGPENDING` and `__SIGPENDINGALL` keep each signal's bit in a 32-bit `unsigned`, so signals 33 to 64 are never reported as pending. sig_send() also passes the mask through its `int rc`, so if signal 32 is pending, the sign extension reports all of 32 to 64. select() and poll() use the same mask for signalfds.
- Example: Block all real-time signals, kill (getpid (), SIGRTMIN + 5): sigpending() returns an empty set, and poll() on a signalfd for it times out. After kill (getpid (), SIGRTMIN), sigpending() returns ffffffff80000000, expected 2080000000 with Cygwin's numbers.
- Fix: Make `bit` a sigset_t in both cases, and in sig_send() return `pending` directly instead of assigning it to the int rc.
- Run: `./run sigproc/rtpending.c`
- Printed:

		BUG: SIGRTMIN+5 is pending: sigpending() returns 0, says 0 (expected 1), set 0; poll() of the signalfd returns 0 (expected 1)

## After exec(), SA_RESETHAND, siginterrupt() and SA_NOCLDSTOP still have an effect

- Line 151, medium, ran on Windows.
- Problem: signal_fixup_after_exec() resets handlers and masks, but keeps all sa_flags except SA_SIGINFO, and also the flag PID_NOCLDSTOP of the process. Linux sets sa_flags to 0. As signal() keeps most flags, the new program's signal handlers then work differently, depending on what the previous program did.
- Example: A program calls siginterrupt (SIGALRM, 1), sigaction (SIGUSR2, SIG_DFL with SA_RESETHAND) and sigaction (SIGCHLD, SIG_DFL with SA_NOCLDSTOP), then exec(). In the new program, after signal(): a read() fails with EINTR instead of restarting, the handler of SIGUSR2 only works once, and a stopped child sends no SIGCHLD.
- Fix: In signal_fixup_after_exec(), set sa_flags = 0 for all signals except SIGSTOP (which needs the flags that sigalloc() sets), and clear PID_NOCLDSTOP in myself->process_state.
- Run: `./run sigproc/execflags.c`
- Printed:

		BUG: after exec(), signal (SIGALRM, h), a read() that SIGALRM interrupts returns -1, Interrupted system call (expected 1, as signal() sets SA_RESTART)

## SIGCONT doesn't discard pending stop signals, nor do stop signals discard SIGCONT

- Line 1410, medium, ran on Windows. The list has it at winsup/cygwin/exceptions.cc:1616, because [that file](../exceptions/bugs.md) has the same bug.
- Problem: POSIX and Linux discard pending SIGSTOP, SIGTSTP, SIGTTIN and SIGTTOU when SIGCONT is generated, and a pending SIGCONT when a stop signal is generated. pending_signals::add() just queues them. So a process that has been continued stops again when it unblocks the old SIGTSTP.
- Example: Block SIGTSTP, kill (getpid (), SIGTSTP), kill (getpid (), SIGCONT), sigpending(): SIGTSTP is still pending, expected: not pending.
- Fix: In pending_signals::add(), under the lock, call clear() for the four stop signals if the new one is SIGCONT, and for SIGCONT if the new one is a stop signal.
- Run: `./run sigproc/contstop.c`
- Printed:

		BUG: SIGTSTP blocked and pending, then SIGCONT: is SIGTSTP still pending: 1 (expected 0)

## With SIGCHLD ignored, wait() returns children instead of failing with ECHILD

- Line 369, medium, ran on Windows.
- Problem: If SIGCHLD is set to SIG_IGN, POSIX and Linux reap the children by themselves: wait() blocks until all have ended, and then fails with ECHILD. PROC_CLEARWAIT and PROC_WAIT first give an ended child to the waiting threads, and only then remove the others. So the result also depends on timing: if the child ended before waitpid(), it may already be gone.
- Example: signal (SIGCHLD, SIG_IGN), fork(), the child exits after 50 ms, waitpid (-1, &st, 0) returns the child, expected -1 with ECHILD.
- Fix: Run the loop that removes ended children if SIGCHLD is ignored before scanning the waiters, at scan_wait.
- Run: `./run sigproc/ignchld.c`
- Printed:

		BUG: with SIGCHLD ignored, waitpid() returned a child in 20 of 20 cases (expected 0: always -1, ECHILD)

## ru_maxrss of RUSAGE_CHILDREN and wait4() is the sum of all children, not the maximum

- Line 1348, medium, ran on Windows.
- Problem: stopped_or_terminated() adds up the resources of ended children with add_rusage(), which also adds ru_maxrss (resource.cc, line 46). On Linux, ru_maxrss is that of the largest descendant. So tools that show the memory of a command which starts many processes show far too much.
- Example: 10 children, one after the other, use 25 MB each: getrusage (RUSAGE_CHILDREN) says ru_maxrss 259224, expected about 25936.
- Fix: In add_rusage() in resource.cc, set r1->ru_maxrss to the larger of the two values.
- Run: `./run sigproc/maxrss.c`
- Printed:

		BUG: 10 children used up to 25936 kB each, RUSAGE_CHILDREN says ru_maxrss 259224 (expected 25936)

## Blocked signals that are pending get lost at exec()

- Line 133, low, ran on Windows.
- Problem: The queue of pending signals is in NO_COPY memory of the old process, and nothing passes it on to the new one. POSIX and Linux keep pending signals pending across exec(). Cygwin passes on the signal mask, but not the signals.
- Example: Block SIGUSR1, kill (getpid (), SIGUSR1), exec(): in the new program, sigpending() says that SIGUSR1 isn't pending, expected: pending.
- Fix: Before the old process ends, when the new one is ready, let it send the packets that are still in sigq to the new process with sig_send().
- Run: `./run sigproc/execpending.c`
- Printed:

		BUG: after exec(), SIGUSR1 is blocked: 1, and pending: 0 (expected 1 and 1)

## kill() fails with ESRCH for a child that is just exiting

- Line 189, low, ran on Windows.
- Problem: A child that ends first sets EXITCODE_SET in its exitcode, and only later the parent's proc_waiter() sets PID_EXITED. In between, for about 1 ms or more, `_pinfo::kill()` considers the process alive, but proc_can_be_signalled() refuses it with ESRCH. Before and after that, and always on Linux, kill() returns 0 until the child is reaped.
- Example: The parent calls kill (pid, SIGCONT) and waitpid (pid, &st, WNOHANG) in a loop until waitpid() returns the child, which exits after 30 ms: kill() fails with ESRCH (rarely EACCES) near the end, expected: always 0.
- Fix: In sig_send(), or in `_pinfo::kill()`, treat a process whose exitcode has EXITCODE_SET, or which ends during the call, like one with PID_EXITED: return 0 without sending anything.
- Run: `T=60 ./run sigproc/killexiting.c`
- Printed:

		BUG: with 49 of 50 children that were just exiting, kill() failed before waitpid() returned them (expected 0); 48 x No such process; 1 x Permission denied; for up to 3.2 ms; 0 within the first 20 ms

## kill() without permission fails with EACCES instead of EPERM

- Line 677, low, ran on Windows.
- Problem: If OpenProcess() fails in sig_send(), `__seterrno()` turns ERROR_ACCESS_DENIED into EACCES. POSIX and Linux use EPERM, and EACCES isn't an error of kill() at all. Programs that check for EPERM take the wrong branch.
- Example: kill (pid of an elevated Cygwin process, SIGTERM) from a process that isn't elevated: errno is EACCES, expected EPERM.
- Fix: After OpenProcess() and DuplicateHandle() have failed in sig_send(), set errno to EPERM if the Windows error is ERROR_ACCESS_DENIED.
- Run: `./run sigproc/killperm.c x; (ADMIN=1 T=20 ./run -c ./killperm &); sleep 6; ./run -c './killperm x'`
- Printed:

		BUG: kill (1687 of an elevated process, SIGTERM) returns -1, Permission denied (expected -1, EPERM)

## SigPnd in /proc/PID/status is 0 although a blocked signal is pending

- Line 1564, low, ran on Windows.
- Problem: The case `__SIGPENDINGALL` only reports a signal if find_tls() finds a thread that doesn't block it. That is the wrong way around: a signal stays pending because all threads block it, and then find_tls() returns NULL. So a process with one thread always shows SigPnd 0.
- Example: Block SIGUSR1, kill (getpid (), SIGUSR1), read /proc/self/status: SigPnd is 0, expected 20000000.
- Fix: Add the bit of every signal in the queue to `*pack.mask`, without looking at masks or threads. That also avoids reading the mask of a thread that may have ended.
- Run: `./run sigproc/procpending.c`
- Printed:

		BUG: SIGUSR1 is blocked (SigBlk 20000000) and pending (1), /proc/self/status says SigPnd 0 (expected 20000000)

## Each thread that has called waitpid() leaks an event handle when it ends

- Line 389, low, ran on Windows.
- Problem: `_cygtls::remove_wq()` only closes the thread's event if the list of waiting threads isn't empty at that moment. Usually nobody else waits when a thread ends, so the handle stays open.
- Example: 500 threads, one after the other, call waitpid (-1, NULL, WNOHANG) and end: the process has 500 more handles than before, expected about 0.
- Fix: Remove the condition `waitq_head.next`, as the loop below it copes with an empty list.
- Run: `./run sigproc/threadwait.c`
- Printed:

		BUG: 500 threads which call waitpid() leave 500 more handles behind (expected about 0; without waitpid(): 0)

## If a request for /proc/PID data can't be sent, two handles are closed twice

- Line 872, low, ran on Windows.
- Problem: When sig_send() fails for a `__SIGCOMMUNE`, it closes the process handle and the reading end of the pipe in the caller's siginfo_t, but leaves their values there. `_pinfo::commune_request()` then closes the same values again. Meanwhile, another thread may have got one of them for a new file or socket, which is then closed.
- Example: Read /proc/PID/cmdline of a process whose signal pipe is full (or which ends at that moment). Under strace, Windows reports the second CloseHandle() as an invalid handle, expected none.
- Fix: Delete the block `if (communing && rc)` at the end of sig_send(), as commune_request(), the only caller, closes both handles in any case.
- Run: `T=60 ./run sigproc/communeclose.c`
- Printed:

		BUG: reading /proc/854/cmdline of a process whose signal pipe is full closes 1 invalid handles, before that 0 (expected 0)

## After exec(), reaping a child from before closes an uninitialized handle value

- Line 1088, low, ran on Windows.
- Problem: cygheap_exec_info::reattach_children() makes a pinfo with the constructor for inherited children, which doesn't initialize winpid_hdl (pinfo.cc, pinfo::pinfo (HANDLE, pinfo_minimal&, pid_t)). When the child is reaped, pinfo::release() passes that stack garbage to NtClose(). In my runs it was 0 or 0x800000000, which does no harm, but a value that is a valid handle would close something else.
- Example: Start 5 children, exec() another program, and wait for them there: under strace, Windows reports 5 invalid handles, and none for children that the new program starts itself.
- Fix: Add winpid_hdl (NULL) to the initializers of that constructor in pinfo.cc.
- Run: `T=60 ./run sigproc/execgarbage.c`
- Printed:

		BUG: reaping 5 children from before exec() closed 5 invalid handles, 5 new ones 0 (expected 0)

## What else was checked

I read all of sigproc.cc and what it works with (wait.cc, pinfo.cc, exceptions.cc, cygtls.cc, cygheap.cc, cygthread.cc, fork.cc and the exec part of spawn.cc), and all 21 bugs show up with the unchanged DLL; where Linux has the feature, it does what I give as expected. Not bugs: the fields that the second constructor of child_info_spawn leaves alone, signals to threads that are just ending (only slow), and a suspected endless hang when /proc is read from a process with a full signal queue. Not settled: the two events for a full signal pipe (sigflush_evt, sigflush_done_evt) could make a thread wait until the next signal if the pipe gets empty at the wrong moment, but I could not show that. Not reported, as it is slowness and belongs to exceptions.cc: a flood of kill() calls without pauses blocks a busy process for up to a minute, because call_signal_handler(), when called from sigdelayed, waits with incyg 0, and the signal thread tries for about 160 ms per signal to interrupt it.
