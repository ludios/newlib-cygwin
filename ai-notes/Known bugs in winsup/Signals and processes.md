# Signals and processes

[Known bugs in winsup](../Known%20bugs%20in%20winsup.md) explains this list.

## winsup/cygwin/exceptions.cc

[Programs and details](../../prime/bugs/exceptions/bugs.md)

- 663 (high): SIGSEGV handler isn't called for faults in Cygwin functions, their callbacks and signal handlers. Fix: In scripts/gendef, give `_sigbe` and sigdelayed a .seh_handler that names exception::handle, with @except. Tried in a changed DLL: all cases of the program were ok. [handler_missed.c]
- 842 (high): A fault whose signal is blocked or ignored loops forever instead of killing the process. Fix: Before sig_send(), if the signal is in me.sigmask or its handler is SIG_IGN, set the handler to SIG_DFL and remove the signal from the mask, as Linux does. (Tried.) [blocked_fault.c]
- 1944 (high): A second signal overwrites the handler that already runs on the alternate stack. Fix: If the current stack pointer is already inside the alternate stack, start from it instead of from the top. (Tried.) [nested_altstack.c]
- 1248 (high): Closing a console window kills programs before their SIGHUP handler is done; bash loses its history. Fix: After sending SIGHUP, wait in ctrl_c_handler() until the process ends, unless SIGHUP is ignored; Windows limits that to about 5 s anyway. With a simple Sleep (INFINITE) there, bash saved its history in 4 of 4 cases. [closebash.c]
- 2091 (medium): A SIGSEGV handler can't change the registers in its ucontext_t, so it is called forever. Fix: After a SA_SIGINFO handler returned, if thissi.si_cyg is set, copy context1.uc_mcontext back to its context(). (Tried.) [change_rip.c]
- 2061 (medium): A fault in a signal handler doesn't reach the program's handler, even on the normal stack. Fix: Call the program's handler through a small noinline function that has an "exception protect;" object, so exception::handle() is found first. (Tried.) [handler_in_handler.c]
- 642 (medium): Faults on a makecontext() stack end the process without calling the program's handler. Fix: In myfault_altstack_handler(), if the stack pointer is outside the limits in the TEB and no `__try` block is active, call exception::handle() with the record and context. In a changed DLL, this also fixed most faults on the alternate signal stack. [uc_fault.c]
- 1633 (medium): SIGKILL and SIGSTOP have no effect after the main thread called pthread_exit(). Fix: If `_main_tls->initialized` is 0, use a thread from cygheap->find_tls (si.si_signo, issig_wait). That fixed SIGKILL in a changed DLL; for stop signals, also remember which thread has stopped, so that SIGCONT goes to it. [mainexit.c]
- 1718 (medium): SIGTSTP, SIGTTIN and SIGTTOU stop processes of orphaned process groups. Fix: Before "goto stop" for these three signals, discard the signal if no process of the group has a parent in another group of the same session. [orphan_tstp.c]
- 880 (medium): pause(), sigsuspend(), nanosleep() and poll() fail with EINTR after SIGSTOP and SIGCONT. Fix: In cygwait.cc, if the armed function is sig_handle_tty_stop(), call call_signal_handler() and go on waiting, also with cw_sig_eintr. That fixed all but poll() in a changed DLL; select.cc has its own wait, which needs the same. Also reported for signal.cc:136. Also in select.cc. [pause_stop.c]
- 1836 (medium): read() restarts although the first handler has no SA_RESTART, if another signal follows. Fix: Combine the SA_RESTART flags of all handlers that the loop has called with &, and return that. (Tried.) [restart_last.c]
- 2343 (medium): makecontext() with fewer than 4 arguments lets the function overwrite uc_link. Fix: On x86_64, reserve at least 4 slots (stack_args = MAX (argc, 4)), and use stack_args instead of argc for the slot of uc_link and for rbx. [uc_printf.c]
- 1870 (medium): For asynchronous signals, ucontext_t has only the instruction pointer of the interrupted code, not its other registers. Fix: Unwind a second time if sigdelayed is the caller, as its unwind data describes all the registers that it has saved. [rip_profile.c]
- 1417 (medium): During sigsuspend(), the handler runs with the old signal mask. Fix: Compute newmask from `_my_tls.sigmask` instead of oldmask, and still return oldmask to be restored later. This fixed the handler's mask in a changed DLL. Also reported for signal.cc:558. [sigsusp_mask.c]
- 2131 (medium): setcontext() and swapcontext() stall for 0.2 to 0.3 s if they unblock a pending signal. Fix: In setcontext(), increment incyg around set_signal_mask(), and call `_my_tls.call_signal_handler()` before decrementing it again, as abort() does. (Tried.) [uc_stall.c]
- 1038 (medium): gdb stops with SIGTRAP whenever a signal hits computing code. Fix: If being_debugged(), don't set the trap flag, but redirect the thread directly with SetThreadContext(), as was done before the single step was added. Upstream's new code sets the flag, too. [gdb_trap.sh]
- 803 (medium): int3 and the trap flag end the process as a normal exit instead of SIGTRAP. Fix: Map both codes to SIGTRAP, with TRAP_BRKPT and TRAP_TRACE if they get defined. Advance Rip by 1 for int3, or a handler that returns gets called forever. [int3.c]
- 1393 (medium): Handlers set with sigset() don't interrupt system calls. Fix: In sigset(), call sigaction() with the handler, an empty sa_mask and sa_flags = 0 instead of signal(). [sigset_restart.c]
- 1079 (low): sigwaitinfo() resets the handler of a signal with SA_RESETHAND. Fix: Skip the SA_RESETHAND step if the signal goes to a thread that waits in sigwait(), e.g. by passing a copy of the sigaction without that flag when issig_wait is set. [sigwait_reset.c]
- 825 (low): error_start runs its command for faults that the program handles itself. Fix: Only call try_to_debug() there if the handler of the signal is SIG_DFL or SIG_IGN, or if the signal is blocked. [error_start.sh]
- 445 (low): cygwin_stackdump() leaves a closed handle as standard error; messages then go into another file. Fix: Remember GetStdHandle (STD_ERROR_HANDLE) before replacing it, and set it again before NtClose (h). [stackdump_stderr.c]
- 1888 (low): uc_stack in the context of a handler has the wrong address and a negative size. Fix: Set ss_sp to DeallocationStack, or to StackLimit if that is NULL, and ss_size to StackBase - ss_sp. (Tried.) [uc_stack.c]
- 1736 (low): Stopping by SIGTSTP overwrites the program's sa_mask and sa_flags of that signal. Fix: Make thissig a pointer, and let it point to global_sigs[SIGSTOP] there. [tstp_flags.c]
- 1336 (low): sighold(0), sigrelse(0), sigignore(0) and sigset(0) succeed instead of failing with EINVAL. Fix: Check "sig <= 0" in sighold(), sigrelse() and sigset(); sigignore() calls sigset(). [sighold0.c]
- 761 (low): si_code of SIGSEGV for addresses outside user space comes from an uninitialized variable. Fix: Initialize m.State with MEM_FREE before calling VirtualQuery(). (Tried.) [segv_code.c]

## winsup/cygwin/signal.cc

[Programs and details](../../prime/bugs/signal/bugs.md)

- 795 (high): sigaltstack (&new, &old) returns the new stack in old instead of the previous one. Fix: Make a copy of me.altstack, with ss_flags computed, before looking at ss, and copy that to oss at the end. [sigaltstack.c]
- 50 (medium): signal() keeps SA_RESETHAND and other flags of an earlier sigaction(), even across exec(). Fix: In signal(), set sa_flags to SA_RESTART, or to `_SA_NORESTART` alone if that was set, and clear PID_NOCLDSTOP for SIGCHLD. In signal_fixup_after_exec(), set sa_flags to 0, except for SIGSTOP, which must keep those from sigalloc(). Also in sigproc.cc. [signal_flags.c]
- 97 (medium): nanosleep(), clock_nanosleep() and sigtimedwait() with a huge tv_sec return at once. Fix: Limit tv_sec before multiplying, e.g. to 800000000000, here and in sigtimedwait() (line 693). Also in posix_timer.cc, thread.cc, timerfd.cc. [nanosleep_long.c]
- 271 (medium): When a group leader exits, only the first of its stopped children gets SIGCONT. Fix: Let `_pinfo::kill()` work on a copy of the siginfo_t. [orphan.c]
- 369 (medium): kill() of a process group fails with ESRCH if its only processes are zombies. Fix: If nothing was found, also look for zombies of that group among the process's own children (chld_procs in sigproc.cc), and return 0 if there is one. winpids doesn't list zombies, so changing the check in line 369 isn't enough. [kill_group.c]
- 382 (medium): kill() of a group or of -1 fails if only one of the processes can't be signalled. Fix: Count the processes that could be signalled, and only return -1 if there is none. [perm.c]
- 748 (medium): sigqueue() returns 1 instead of -1 if sending fails. Fix: Return dest->kill (si), which returns -1 for errors and 0 for zombies. [sigqueue_full.c]
- 373 (medium): kill (0, sig) skips processes of the group that have another controlling terminal. Fix: Remove the comparison of ctty. Comparing pgid is enough. [kill0_ctty.c]
- 56 (medium): signal (sig, SIG_IGN) doesn't discard a pending signal. Fix: Call sig_clear (sig, true) in signal(), too, and in both functions for every signal whose default action is to ignore it, if the action becomes SIG_DFL. [signal_ign_pending.c]
- 411 (medium): abort() leaves all other signals blocked if the SIGABRT handler uses longjmp(). Fix: Start from `_my_tls.sigmask` instead of sigfillset(), and only remove SIGABRT. [abort_mask.c]
- 226 (medium): sigprocmask (how, &m, &m) uses the old mask as the new one. Fix: Copy `*set` to a local variable before writing `*oldset`. [sigprocmask_same.c]
- 643 (medium): sigwaitinfo() with an invalid info pointer hangs, and the process can't be killed. Fix: Copy infodata to a local variable under the lock, and to `*info` after unlocking. [sigwaitinfo_efault.c]
- 769 (medium): After SS_DISABLE, sigaltstack() doesn't report SS_DISABLE, so restoring that state fails with ENOMEM. Fix: Set me.altstack.ss_flags to SS_DISABLE there, as `_cygtls::init_thread()` does. [sigaltstack_misc.c]
- 458 (low): sigaction() adds the signal itself to the sa_mask that it returns later. Fix: Leave sa_mask as it is, and add the signal to deltamask in `_cygtls::interrupt_setup()` (exceptions.cc) if SA_NODEFER isn't set. Swap lines 475 and 476. [sigaction_old.c]
- 760 (low): sigaltstack() in a handler on the alternate stack succeeds instead of failing with EPERM. Fix: Compare the address of a local variable with the stack before changing it, as is done for oss. [sigaltstack_misc.c]
- 811 (low): sigaltstack() with an invalid pointer returns 14 instead of -1. Fix: Return -1 there. [sigaltstack_misc.c]
- 273 (low): kill (pid, 0) returns 0 for a process that may not be signalled. Fix: For signal 0 and another process, try OpenProcess (PROCESS_DUP_HANDLE) as sig_send() does, and fail with EPERM if access is denied. [perm.c]
- 577 (low): sigpause() (XSI version) with an invalid signal waits instead of failing with EINVAL. Fix: Return -1 if sigdelset() fails. [sigpause_invalid.c]
- 92 (low): clock_nanosleep() accepts clocks that don't exist, and then uses an uninitialized time. Fix: Return EINVAL if get_clock (clk_id) is NULL. [clock_invalid.c]
- 343 (low): kill (INT_MIN, sig) signals every process, and killpg (-pid, sig) signals the process pid. Fix: Return ESRCH for INT_MIN in kill0(), and EINVAL for a negative group in killpg(). [kill_group.c]
- Listed elsewhere: 136 (exceptions.cc:880, pause_stop.c), 460 (posix_timer.cc:171, coalesced.c), 275 (sigproc.cc:677, killperm.c), 748 (sigproc.cc:1493, queuefull.c), 558 (exceptions.cc:1417, sigsusp_mask.c), 640 (posix_timer.cc:544, deletepending.c).

## winsup/cygwin/sigproc.cc

[Programs and details](../../prime/bugs/sigproc/bugs.md)

- 308 (high): waitpid() misses a signal that arrives just before it waits; even SIGKILL fails then. Fix: In PROC_WAIT, set clearing = `!!_my_tls.current_sig` instead of false, after linking the waiter and under the lock. Tried: 3 runs of 20 s were ok, and also the run with the Sleep(). [waitrace.c]
- 1444 (high): A signal pending for one thread swallows the same signal for other threads. Fix: Only drop the packet if q->sigtls == pack.sigtls, too. Tried, and the program prints ok. [threadpending.c]
- 1493 (medium): With 1024 blocked signals pending, a process uses 100% CPU and ignores SIGKILL. Fix: Always read the pipe, keep some slots of sigs[] for standard signals and SIGKILL, and drop what doesn't fit. Let sig_send() return -1 with EAGAIN if the queue or the pipe is full. Also reported for signal.cc:748. [queuefull.c]
- 338 (medium): waitpid() hangs with WCONTINUED, and with WUNTRACED if SA_NOCLDSTOP is set. Fix: In proc_waiter() (pinfo.cc), replace the two `continue` for stopped and continued children by something that also runs proc_subproc (PROC_CLEARWAIT, 0), and send SIGCHLD with CLD_CONTINUED unless SA_NOCLDSTOP is set. Also reported for pinfo.cc:1294. [waitcont.c]
- 1576 (medium): sigpending() and poll() on a signalfd don't work with real-time signals. Fix: Make `bit` a sigset_t in both cases, and in sig_send() return `pending` directly instead of assigning it to the int rc. [rtpending.c]
- 151 (medium): After exec(), SA_RESETHAND, siginterrupt() and SA_NOCLDSTOP still have an effect. Fix: In signal_fixup_after_exec(), set sa_flags = 0 for all signals except SIGSTOP (which needs the flags that sigalloc() sets), and clear PID_NOCLDSTOP in myself->process_state. [execflags.c]
- 369 (medium): With SIGCHLD ignored, wait() returns children instead of failing with ECHILD. Fix: Run the loop that removes ended children if SIGCHLD is ignored before scanning the waiters, at scan_wait. [ignchld.c]
- 1348 (medium): ru_maxrss of RUSAGE_CHILDREN and wait4() is the sum of all children, not the maximum. Fix: In add_rusage() in resource.cc, set r1->ru_maxrss to the larger of the two values. [maxrss.c]
- 677 (medium): kill() without permission fails with EACCES instead of EPERM. Fix: After OpenProcess() and DuplicateHandle() have failed in sig_send(), set errno to EPERM if the Windows error is ERROR_ACCESS_DENIED. Also reported for signal.cc:275. [killperm.c]
- 133 (low): Blocked signals that are pending get lost at exec(). Fix: Before the old process ends, when the new one is ready, let it send the packets that are still in sigq to the new process with sig_send(). [execpending.c]
- 189 (low): kill() fails with ESRCH for a child that is just exiting. Fix: In sig_send(), or in `_pinfo::kill()`, treat a process whose exitcode has EXITCODE_SET, or which ends during the call, like one with PID_EXITED: return 0 without sending anything. [killexiting.c]
- 1564 (low): SigPnd in /proc/PID/status is 0 although a blocked signal is pending. Fix: Add the bit of every signal in the queue to `*pack.mask`, without looking at masks or threads. That also avoids reading the mask of a thread that may have ended. [procpending.c]
- 389 (low): Each thread that has called waitpid() leaks an event handle when it ends. Fix: Remove the condition `waitq_head.next`, as the loop below it copes with an empty list. [threadwait.c]
- 872 (low): If a request for /proc/PID data can't be sent, two handles are closed twice. Fix: Delete the block `if (communing && rc)` at the end of sig_send(), as commune_request(), the only caller, closes both handles in any case. [communeclose.c]
- 1088 (low): After exec(), reaping a child from before closes an uninitialized handle value. Fix: Add winpid_hdl (NULL) to the initializers of that constructor in pinfo.cc. Also reported for pinfo.cc:503. [execgarbage.c]

## winsup/cygwin/pinfo.cc

[Programs and details](../../prime/bugs/pinfo/bugs.md)

- 585 (medium): open() of a terminal by a process that isn't a session leader sets its session to 0. Fix: Add "&& (sid == pid || tc.getsid ())" to the condition in line 536, so that only a session leader can take a terminal that has no session. (Tried.) [sidzero.c]
- 180 (medium): A Windows program that ends with exit (-1) gets exit status 127 instead of 255. Fix: Only call status_exit() for real NTSTATUS errors, e.g. if ((x & 0xf0000000) == 0xc0000000). (Tried.) [exitcode.c]
- 1658 (medium): cygwin_internal (CW_GETPINFO, pid) leaks about 64 KiB per running Cygwin process. Fix: Call release () and set npids = 0 at the start of winpids::set(). (Tried.) [getpinfo.c]
- 194 (medium): wait4(), RUSAGE_CHILDREN and "time" report no CPU time for Windows programs. Fix: After the WaitForSingleObject() there, call fill_rusage (&r, hProcess) and add_rusage (&self->rusage_self, &r). Tested with a changed DLL: 1.123 s for a loop of 1.12 s. [nativetime.c]
- 1294 (medium): SA_NOCLDSTOP has no effect anymore after fork(). Fix: Test global_sigs[SIGCHLD].sa_flags & SA_NOCLDSTOP instead of the process flag, as the FIXME in that line already suggests. (Tried.) [noclinherit.c]
- 1149 (low): /proc/PID/cmdline of a Windows program splits quoted arguments and lacks the last \0. Fix: Split the line by the usual rules for `\"` and quotes, drop the quotes while copying, and count the \0 after the last argument in n. [nativecmd.c]
- 1605 (low): Zombies are missing in /proc, and so in ps. Fix: Look for the "cygpid.N" sections in that directory instead, and open each `_pinfo` by its Cygwin PID. (killpg() fails because kill_pgrp() in signal.cc skips zombies, too.) [zombie.c]
- 1621 (low): Listing processes with CW_GETPINFO_FULL uses at least 65 KiB more memory each time. Fix: Make the buffer larger only the first time and after STATUS_INFO_LENGTH_MISMATCH. (Tried.) [getpinfo.c]
- Listed elsewhere: 1294 (sigproc.cc:338, waitcont.c), 1043 (fhandler/process.cc:1312, native_sig.c), 503 (sigproc.cc:1088, execgarbage.c).

## winsup/cygwin/spawn.cc

[Programs and details](../../prime/bugs/spawn/bugs.md)

- 549 (high): Starting processes in two threads at once mixes up the pipes that waitpid() relies on. Fix: Hold one lock in worker() from before set() until after postfork(), or until CreateProcess() for an exec. A DLL with such a lock passed race.c three times and 60 rounds of execlost.c. fork() should take the same lock. [race.c]
- 341 (medium): exec() overflows a cygheap block if another thread starts a child; the new program crashes. Fix: In child_info_spawn::record_children() (sigproc.cc), which runs with the lock held, enlarge moreinfo with crealloc_abort() to the current number of children before filling it. A DLL with this change had no crash in 75 rounds. [execcrash.c]
- 600 (medium): exec() hangs for 80 s if another thread calls system(), `spawn*()` or fork() at that moment. Fix: Take both locks in the same order everywhere. A lock in worker() that is taken before set() and held until after postfork() fixed it for system(); fork() has to take it, too (execforkhang.c shows the hang with fork()). Also in fork.cc. [exechang.c]
- 888 (medium): system() gives up when a signal handler runs, while the command goes on. Fix: For `_P_SYSTEM`, repeat waitpid() while it fails with EINTR, as in the example in POSIX. [sysintr.c]
- 267 (medium): system() loses sa_flags and sa_mask of the program's SIGINT and SIGQUIT handlers. Fix: Save and restore both with sigaction() and a struct sigaction instead of signal(). [sysflags.c]
- 246 (medium): Two overlapping system() calls in different threads leave SIGINT and SIGQUIT ignored forever. Fix: As glibc does: count the running system() calls under a lock. Only the first saves the handlers and sets SIG_IGN, and only the last one restores them. [systhreads.c]
- 150 (medium): execvp() and posix_spawnp() overflow a 32 KB buffer if the program name is longer. Fix: In the loop, skip a directory if its length plus strlen (name) + 2 exceeds NT_MAX_PATH. If nothing is found because of that, set ENAMETOOLONG. [longname.c]
- 55 (medium): exec functions ignore errors of the path: execvp() crashes for a symlink loop, "/bin/sh/" runs. Fix: After buf.check() in perhaps_suffix(), return NULL with err = buf.error if that is set. [execerr.c]
- 1105 (medium): exec() of a script that is its own interpreter runs for 18 s and then crashes. Fix: Count the rounds of the loop and fail with ELOOP after a few. Linux allows about 5. [selfscript.c]
- 979 (medium): spawnl() with more than 255 arguments and execl() with more than 1023 overflow the stack. Fix: Count the arguments in a first pass with va_arg(), then allocate argv with that size, as glibc does. Also in exec.cc. [many.c]
- 1355 (medium): A failed posix_spawn() leaves a zombie that the program doesn't know of. Fix: In do_posix_spawn() in newlib/libc/posix/posix_spawn.c, call waitpid (p, NULL, 0) after an error, and repeat it on EINTR. The child ends at once in this case. [zombie.c]
- 158 (medium): execvp() fails with ENOENT instead of EACCES for a file that may not be run. Fix: In find_exec(), remember EACCES in `err` when a candidate is skipped for its permission or is a directory. Let the callers return -1 if it returns NULL, instead of passing "". Also in exec.cc. [execacces.c]
- 380 (low): A Windows program can't get more than about 10900 CJK characters: E2BIG. Fix: In linebuf::fromargv() in winf.cc, if ix >= MAXWINCMDLEN, compare the result of sys_mbstowcs (NULL, 0, buf) with the limit before failing. [e2big.c]
- 260 (low): If system() can't start the shell, it runs the program's own pthread cleanup handler. Fix: Remember in arm() that the handler was pushed, and only pop it then. Otherwise, only send `__SIGNOHOLD` in the destructor. [syscleanup.c]
- 1094 (low): execve() with an empty argv[] fails with E2BIG. Fix: Check whether argv is NULL instead of argc, and if ac_in is 0, use one empty string as argv[0], as Linux does. [argc0.c]
- 1210 (low): execvp() fails with ENOEXEC for a script whose first line is "#! " and nothing else. Fix: Write `while (len && (ptr[len - 1] == ' ' || ptr[len - 1] == '\t'))`. [blank.c]
- 815 (low): spawn with a full table of children leaves a suspended process behind forever. Fix: Call TerminateProcess (pi.hProcess, 1) before closing the handles, as fork() does in its cleanup code. The branch for `!child` above needs the same. [full.c]
- 811 (low): system(), popen() and `spawn*()` ignore SCHED_RESET_ON_FORK. Fix: For modes other than `_P_OVERLAY`, use the code at the start of frok::parent() in fork.cc that computes nice value, policy and priority class, e.g. as a shared function. [sched.c]
- 904 (low): After execve() failed with EFAULT, each signal from another process takes 100 ms. Fix: Restore sendsig and clear exec_sendsig in one place at the end of worker(), if reset_sendsig is set, for all errors. reset_sendsig must be volatile because of `__try`. [kill.c]

## winsup/cygwin/dcrt0.cc

[Programs and details](../../prime/bugs/dcrt0/bugs.md)

- 1184 (medium): No SIGHUP for the foreground process group when a session leader exits. Fix: In do_exit(), find out before close_all_files() whether the session of the terminal is our own, and use that result for the SIGHUP. (Tried.) [hangup.c]
- 415 (medium): fork() fails on an alternate signal stack and on a makecontext() stack. Fix: In fork.cc, if the stack pointer isn't between StackLimit and StackBase of the TEB, use StackLimit for ch.stacklimit and as the start of the copied stack. The other stack is in the heap, data or mmap() memory, which fork() copies anyway. [altfork.c]
- 1067 (medium): After cygwin_dll_init(), open() etc. fail with EFAULT and the main thread gets no signals. Fix: In `_cygtls::call2()`, return before remove() if func is dll_crt0_1, and decrement `_my_tls.incyg` before the `return` for dynamically_loaded in dll_crt0_1(). With both changes, and the signal thread started, paths and signals worked in my tests. [dynload.c]
- 521 (medium): A Cygwin program dies at startup if a Windows launcher passes on its STARTUPINFO. Fix: In get_cygwin_startup_info(), ignore a child_info of type `_CH_SPAWN` or `_CH_EXEC` if its parent_winpid isn't the real parent of the process (InheritedFromUniqueProcessId of ProcessBasicInformation). [launcher.c]
- 1162 (medium): Stopped jobs stay stopped forever when their shell exits. Fix: In do_exit(), for each other process group of a child in the same session, check whether any member still has a parent in another group of that session. If not, and a member is stopped, send SIGHUP and SIGCONT to the group. [orphan.c]
- 908 (low): `__argv` and program_invocation_name point to freed stack after cygwin_dll_init(). Fix: Use malloc() instead of alloca() for `line` if dynamically_loaded is set. [dynargv.c]
- 918 (low): A program hangs before main() if its command line is blank. Fix: If build_argv() found no argument, make an `__argv` with the name of the program (global_progname) as its only element. [blank.c]
- Listed elsewhere: 267 (glob.cc:351, brace.c).

## winsup/cygwin/posix_timer.cc

[Programs and details](../../prime/bugs/posix_timer/bugs.md)

- 171 (high): Interval timer silently stops forever once one of its queued signals is discarded. Fix: In sigproc.cc, call disarm_overrun_event() of the timer whenever pending_signals::add() or pending_signals::clear() discards a packet with SI_TIMER. Together with sending the signal outside of srwlock (see the deadlock below), this made both programs print ok with a changed DLL. Also reported for signal.cc:460. [coalesced.c]
- 544 (high): Signal still pending after timer_delete() makes the DLL use the freed timer. Fix: Keep a list of the living timers under a global lock, and let the three callers of disarm_overrun_event() look up si_tid in it first, holding the lock during the call. Or remove the timer's packets from the signal queue and from each thread's infodata in timer_delete(). Also reported for signal.cc:640. [deletepending.c]
- 50 (high): SIGEV_THREAD timer keeps a pointer to the program's attributes; later timer_delete() hangs. Fix: Copy the attributes into the timer_tracker in timer_create(), with the detach state set to PTHREAD_CREATE_DETACHED. If pthread_create() fails, disarm the overrun count and go on like after a successful call, instead of returning with the lock held. [attr.c]
- 106 (medium): timer_delete() while a SIGEV_THREAD thread starts: thread uses the freed timer and crashes. Fix: Pass the thread its own copy of the function and the value, and let the timer live until the thread has called disarm_overrun_event(), e.g. with a reference count in timer_tracker. [notifydelete.c]
- 35 (medium): timer_settime() hangs if two threads re-arm the same timer at the same time. Fix: Hold a second SRWLOCK during the whole of settime(), and in the destructor, so that only one thread at a time cancels and re-arms. With such a DLL, 2 * 338970 calls went through without a hang. [tworearm.c]
- 182 (medium): Deadlock of signal thread and timer thread; not even SIGKILL ends the process. Fix: In thread_func(), do the bookkeeping for one-shot timers first, release srwlock, and only then call sig_send(). With such a DLL, the program did all 500000 calls. [ignlock.c]
- 254 (medium): timer_gettime() and getitimer() return negative remaining times. Fix: If the remaining time of an armed timer isn't positive, return the smallest time (1 ns, or 1 us for getitimer()), as Linux does. Also in timerfd.cc. [negative.c]
- 347 (medium): Timers with a huge time, such as LONG_MAX seconds, expire at once. Fix: Limit tv_sec of both times before the conversion, to a value that leaves room for adding the current time and FACTOR. Release srwlock on the error paths of settime(), too. Also in timerfd.cc. [never.c]
- 43 (medium): timer_gettime() returns garbage for a timer that was never armed. Fix: Clear time_spec in the constructor. [fresh.c]
- 200 (medium): Each expiration of a SIGEV_THREAD timer without attributes leaks 80 bytes. Fix: Call pthread_attr_destroy (&default_attr) after pthread_create(). Or create the detached attributes only once, in timer_create(). [leak.c]
- 182 (medium): Timer armed before exec kills the new program if a Windows program started the process. Fix: In thread_func(), don't notify if have_execed is set, unless the timer is itimer_tracker. For that one, whose alarm should survive exec, don't send SI_TIMER with a pointer, but e.g. SI_KERNEL. [execstub.c]
- 290 (low): Invalid pointer in timer_gettime() or timer_settime() leaves the timer locked; wrong errno. Fix: Fill a local itimerspec under the lock, and copy it to the program's memory after releasing the lock. Copy the new value before taking the lock, and set ret to -EFAULT in settime()'s `__except`. [efault.c]
- 437 (low): timer_create() accepts invalid clocks, signals and notification types. Fix: Fail with EINVAL if get_clock (clock_id) is NULL, if sigev_notify is none of the three values, or if it is SIGEV_SIGNAL and sigev_signo isn't between 1 and `_NSIG` - 1. [create.c]
- 405 (low): With more than about 60 armed timers, each timer_settime() leaks a thread handle. Fix: In cygthread::simplestub(), if the function has called auto_release() (func is NULL), close h and free the cygthread before the thread ends. [handles.c]
- 565 (low): setitimer() crashes with a null or invalid pointer. Fix: Wrap the accesses in `__try` / `__except` (EFAULT), as getitimer() does, and treat value == NULL as zeros. [setnull.c]

## winsup/cygwin/sched.cc

[Programs and details](../../prime/bugs/sched/bugs.md)

- 466 (medium): With more than 64 CPUs, all affinity functions mix up the CPUs of different processor groups. Fix: Use NBBY * sizeof (`__cpu_mask`) for wordsize in getgroup() and setgroup(). After that, `__sched_getaffinity_sys()` also needs the real number of CPUs of each group (GetActiveProcessorCount), as its fullmask claims 128 CPUs for groups of 64 + 32. [groups.c]
- 684 (medium): sched_setaffinity() always fails on Windows 11 with more than one processor group. Fix: If there are several groups, also call SetProcessAffinityMask() if the wanted group is the primary group of the process. For another group, call SetThreadGroupAffinity() for each thread, and only fail if Windows refuses. [setgroups.c]
- 686 (medium): sched_setaffinity(0) pins all threads of the process, not only the calling thread. Fix: If pid is 0 and the process has more than one pthread, use sched_set_thread_affinity() and sched_get_thread_affinity() with GetCurrentThread(). A process with a single thread must still set the process affinity, because programs started by taskset inherit that. [self.c]
- 495 (medium): sched_getaffinity() succeeds with an incomplete or empty set if the set is too small. Fix: In `__sched_getaffinity_sys()` and sched_get_thread_affinity(), fail with EINVAL if sizeof_set isn't a multiple of sizeof (`__cpu_mask`) or has fewer bits than the system has CPUs. In the functions that set the affinity, first copy the set into a zeroed cpu_set_t. [size.c]
- 670 (low): sched_setaffinity() fails with EBADF instead of EPERM for a process of somebody else. Fix: In both functions, set status to EPERM and go to done if OpenProcess() returns NULL. [eperm.c]
- 197 (low): sched_rr_get_interval() returns twice the real time slice with Windows' default settings. Fix: Write slindex = wincap.is_server () ? 0 : 1. Also turn round the check at line 163, which should be if (forwin): now it asks for the process of the foreground window only if there is no such window. [rr.c]
