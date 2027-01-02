# Bugs found in winsup/cygwin/exceptions.cc

[README.md](../README.md) explains this.

## A process that computes dies with STATUS_SINGLE_STEP when a signal arrives

- Line 1038, high, ran on Windows.
- Problem: To deliver a signal to code outside the DLL, interrupt_now() sets the trap flag and waits at most 10 ms for the single step, during which singlestep_handler() is registered. If the thread gets no CPU in that time, the function returns with the trap flag still set and the handler removed, so the step kills the process. The same happens if the instruction faults and the fault gets repaired: the trap flag is still set when the thread goes on.
- Example: 4 processes get SIGALRM from setitimer() every 1 ms and touch pages that their SIGSEGV handler makes accessible. Actual: 2 to 4 of them die within 15 s with exit code 4, the low byte of 0x80000004. On a busy machine, pure computing is enough (step_load.c). Expected: all survive, as on Linux.
- Fix: Take upstream's commits 8572af96b79c, 10abd229e341, 6820ea1032db and 1c1a31a470b0 (permanent vectored handlers that finish the delivery in the thread itself), and 1dfe9f03d4b5, which the first one needs.
- Run: `T=60 ./run exceptions/step_fault.c`
- Printed:

		BUG: a process died with status 0x400

## SIGSEGV handler isn't called for faults in Cygwin functions, their callbacks and signal handlers

- Line 663, high, ran on Windows.
- Problem: Windows can't unwind past `_sigbe`, because the real return address is on Cygwin's signal stack, and the assembler code describes `_sigbe` as an ordinary leaf function. So Windows takes what lies on the caller's stack for return addresses, and often gives up before it finds exception::handle(). Then the process ends without the program's handler, without a stackdump, and if it was started by exec, with exit status 0, as if it had succeeded (that last part is due to pinfo.cc).
- Example: A function with a zeroed local array calls printf ("%s", (char `*)` 16), or scandir() with a filter that faults, or pause(), which gets interrupted by a handler that faults. Actual: wait status 0. Expected: the SIGSEGV handler is called, or the process is killed by SIGSEGV.
- Fix: In scripts/gendef, give `_sigbe` and sigdelayed a .seh_handler that names exception::handle, with @except. Tried in a changed DLL: all cases of the program were ok.
- Run: `./run exceptions/handler_missed.c`
- Printed:

		BUG: fault in signal handler during pause(): wait status 0x0, expected: the handler of SIGSEGV gets called

## A fault whose signal is blocked or ignored loops forever instead of killing the process

- Line 842, high, ran on Windows.
- Problem: exception::handle() sends the signal like any other. If it is blocked, it stays pending, and if it is ignored, it is dropped. Then the faulting instruction runs again, which faults again, and so on, with 100% CPU time.
- Example: sigfillset() and sigprocmask (SIG_SETMASK), as many threads do, or signal (SIGSEGV, SIG_IGN), then write to address 16. Actual: the process still runs after 5 s. Expected: killed by SIGSEGV at once, as on Linux.
- Fix: Before sig_send(), if the signal is in me.sigmask or its handler is SIG_IGN, set the handler to SIG_DFL and remove the signal from the mask, as Linux does. (Tried.)
- Run: `./run exceptions/blocked_fault.c`
- Printed:

		BUG: fault with all signals blocked: the process still runs 5 s after the fault, expected: killed by SIGSEGV

## A second signal overwrites the handler that already runs on the alternate stack

- Line 1944, high, ran on Windows.
- Problem: call_signal_handler() always starts at the top of the alternate stack, even if a handler is already running there. So the second handler overwrites the frames and local variables of the first one.
- Example: Handlers of SIGUSR1 and SIGUSR2 both have SA_ONSTACK, and SIGUSR2 arrives while the first one runs. Actual: both use the same addresses, and the first one's local array is overwritten. Expected: the second one runs below the first one.
- Fix: If the current stack pointer is already inside the alternate stack, start from it instead of from the top. (Tried.)
- Run: `./run exceptions/nested_altstack.c`
- Printed:

		BUG: the 2nd handler overwrote 4096 of 4096 bytes of the 1st one's stack; buffers at 0x100445a60 and 0x100445a60

## Closing a console window kills programs before their SIGHUP handler is done; bash loses its history

- Line 1248, high, ran on Windows.
- Problem: For CTRL_CLOSE_EVENT, ctrl_c_handler() sends SIGHUP and returns FALSE at once. Then Windows ends the process immediately, although it would wait about 5 s for the function to return. So handlers of SIGHUP are cut off.
- Example: Close the console window of an interactive bash with new history. Actual: the history file was written in 0 of 4 cases. Expected: always, as with kill -HUP (4 of 4). close_event.c shows the same with a handler that takes 0.3 s.
- Fix: After sending SIGHUP, wait in ctrl_c_handler() until the process ends, unless SIGHUP is ignored; Windows limits that to about 5 s anyway. With a simple Sleep (INFINITE) there, bash saved its history in 4 of 4 cases.
- Run: `T=70 ./run exceptions/closebash.c`
- Printed:

		BUG: closing the console window: bash saved its history in 0 of 4 cases

## After SIGSTOP, a multithreaded process can hang for good, and so can kill() in other processes

- Line 914, medium, ran on Windows.
- Problem: sig_handle_tty_stop() suspends all other threads wherever they are, also while they own internal locks. If one owns the lock of the thread list, the signal thread waits for it forever, so neither SIGCONT nor SIGKILL works anymore. If one is in sig_send(), it owns the named mutex of the process, and each other process that calls kill() for it hangs.
- Example: Stop and continue a process with 2 threads that create and join threads, or with a thread that calls kill (getpid (), SIGUSR1) in a loop. Actual: it hangs within about 10 rounds. Expected: it goes on after each SIGCONT. gdb showed a suspended thread in init_cygheap::add_tls() and the signal thread waiting in find_tls().
- Fix: Don't leave a thread suspended while it is inside the DLL (incyg, or inside_kernel()): resume it and try again, or let it stop itself when it leaves the DLL or waits in cygwait().
- Run: `T=50 ./run exceptions/stopcont.c`
- Printed:

		BUG: a thread that sends signals: since 8 s, kill (pid, SIGCONT) doesn't return, in round 1

## A child of fork() in a signal handler crashes when it returns from the handler

- Line 1063, medium, ran on Windows.
- Problem: If a signal interrupts computing code, its handler runs inside singlestep_handler(), i.e. while Windows is still dispatching an exception. A child of fork() returns into that dispatch, whose data in ntdll.dll doesn't exist in the child.
- Example: The handler of SIGALRM interrupts a loop and calls fork(), and both processes return from it. Actual: the child dies with wait status 0x7f00. Expected: it goes on in the loop and exits with 5.
- Fix: Take upstream's commit 6820ea1032db ("Run the signal handler after the exception dispatch"), together with 8572af96b79c, on which it is based.
- Run: `./run exceptions/step_fork.c`
- Printed:

		BUG: the child died when it returned from the handler, status 0x7f00; expected exit code 5

## A SIGSEGV handler can't change the registers in its ucontext_t, so it is called forever

- Line 2091, medium, ran on Windows.
- Problem: After the handler returns, only uc_sigmask is used, and the changed uc_mcontext is never copied back to the context with which exception::handle() goes on. But winsup/doc/new-features.xml says that a SA_SIGINFO handler's changes to the ucontext_t are followed. Programs that skip or emulate a faulting instruction hang.
- Example: A handler of SIGILL adds 2 to uc_mcontext.rip after ud2. Actual: the same instruction faults again and again. Expected: the program goes on behind it, after 1 call.
- Fix: After a SA_SIGINFO handler returned, if thissi.si_cyg is set, copy context1.uc_mcontext back to its context(). (Tried.)
- Run: `./run exceptions/change_rip.c`
- Printed:

		BUG: the handler skips the faulting instruction, but is called again and again

## A fault in a signal handler doesn't reach the program's handler, even on the normal stack

- Line 2061, medium, ran on Windows.
- Problem: The program's handler runs without an exception handler of its own around it. If it interrupted a function such as read(), that function's `__try` block catches the fault, although the signal stack was already changed, and the process crashes at a wrong address. If it handles another fault, Windows marks the new one as nested, and exception::handle() ignores it.
- Example: (1) The SIGALRM handler, called during read(), probes a bad address, and the SIGSEGV handler calls siglongjmp(). (2) The same inside a SIGSEGV handler with SA_NODEFER. Actual: both die with SIGSEGV. Expected: the SIGSEGV handler is called, and the program goes on.
- Fix: Call the program's handler through a small noinline function that has an "exception protect;" object, so exception::handle() is found first. (Tried.)
- Run: `./run exceptions/handler_in_handler.c`
- Printed:

		BUG: fault in the handler of another fault: the program died with wait status 0xb; expected: its SIGSEGV handler gets called

## Faults on a makecontext() stack end the process without calling the program's handler

- Line 642, medium, ran on Windows.
- Problem: Windows refuses to look for exception handlers if the stack pointer is outside the thread's own stack. myfault_altstack_handler() then only helps Cygwin's own `__try` blocks, and a fault of the program silently ends the process, with exit status 0 if it was started by exec. The comment there admits this for the alternate signal stack, but it also hits every coroutine.
- Example: A function started with makecontext() and swapcontext() writes to address 16, and SIGSEGV has a handler. Actual: wait status 0. Expected: the handler is called, or SIGSEGV kills the process.
- Fix: In myfault_altstack_handler(), if the stack pointer is outside the limits in the TEB and no `__try` block is active, call exception::handle() with the record and context. In a changed DLL, this also fixed most faults on the alternate signal stack.
- Run: `./run exceptions/uc_fault.c`
- Printed:

		BUG: wait status 0x0 after a fault on a makecontext() stack; expected: the handler of SIGSEGV gets called

## SIGKILL and SIGSTOP have no effect after the main thread called pthread_exit()

- Line 1633, medium, ran on Windows.
- Problem: sigpacket::process() always delivers SIGKILL and stop signals to `_main_tls`. After pthread_exit() in the main thread, that is only a copy whose thread is gone, so the delivery fails each time.
- Example: main() starts a thread and calls pthread_exit(), then another process calls kill (pid, SIGKILL). Actual: the process lives on. Expected: it is killed. SIGTERM works. SIGSTOP and SIGTSTP have no effect, either.
- Fix: If `_main_tls->initialized` is 0, use a thread from cygheap->find_tls (si.si_signo, issig_wait). That fixed SIGKILL in a changed DLL; for stop signals, also remember which thread has stopped, so that SIGCONT goes to it.
- Run: `./run exceptions/mainexit.c`
- Printed:

		BUG: signal 9 has no effect

## SIGTSTP, SIGTTIN and SIGTTOU stop processes of orphaned process groups

- Line 1718, medium, ran on Windows.
- Problem: The default action of these signals stops the process without checking whether its process group is orphaned. POSIX forbids that, because nobody might ever continue it.
- Example: A child calls setsid() and raise (SIGTSTP), like Ctrl+Z in a program that the terminal itself has started. Actual: it stops. Expected: nothing happens, and it goes on.
- Fix: Before "goto stop" for these three signals, discard the signal if no process of the group has a parent in another group of the same session.
- Run: `./run exceptions/orphan_tstp.c`
- Printed:

		BUG: SIGTSTP stopped the leader of a session; expected: no effect, as its process group is orphaned

## pause(), sigsuspend(), nanosleep() and poll() fail with EINTR after SIGSTOP and SIGCONT

- Line 880, medium, ran on Windows.
- Problem: cygwait() with cw_sig_eintr returns for every armed signal, also if it only stops the process and has no handler. So these functions end although no handler ran. nanosleep() ends too early, and pause() returns although POSIX says that it waits for a handler.
- Example: kill (pid, SIGSTOP), then SIGCONT, for a child in pause(), such as Ctrl+Z and fg. Actual: pause() returns -1 with EINTR. Expected: it goes on waiting, as on Linux. read() does that.
- Fix: In cygwait.cc, if the armed function is sig_handle_tty_stop(), call call_signal_handler() and go on waiting, also with cw_sig_eintr. That fixed all but poll() in a changed DLL; select.cc has its own wait, which needs the same.
- Also in: signal.cc, select.cc
- Run: `./run exceptions/pause_stop.c`
- Printed:

		BUG: pause returned -1, Interrupted system call, after SIGSTOP and SIGCONT; expected: goes on waiting

## read() restarts although the first handler has no SA_RESTART, if another signal follows

- Line 1836, medium, ran on Windows.
- Problem: call_signal_handler() handles all signals that are ready in a loop, and returns only the SA_RESTART flag of the last one. So a signal that should interrupt the system call is forgotten if another one with SA_RESTART comes right after it.
- Example: SIGALRM has a handler without SA_RESTART that blocks all signals, and SIGUSR2, with SA_RESTART, arrives while it runs. Actual: read() waits on, so a timeout made with alarm() is lost. Expected: EINTR.
- Fix: Combine the SA_RESTART flags of all handlers that the loop has called with &, and return that. (Tried.)
- Run: `./run exceptions/restart_last.c`
- Printed:

		BUG: read() still waits 3 s after SIGALRM, whose handler has no SA_RESTART; expected: EINTR

## makecontext() with fewer than 4 arguments lets the function overwrite uc_link

- Line 2343, medium, ran on Windows.
- Problem: The Windows ABI lets a function write to 32 bytes above its return address, but makecontext() only reserves room for the actual arguments and stores uc_link right behind them. So a function that saves its register arguments there, as each variadic one does, overwrites uc_link, and with a stack that ends there, memory behind it.
- Example: makecontext (&c, (void (`*`) (void)) printf, 1, "") with uc_link set. Actual: crash when printf() returns. Expected: goes on at uc_link, as on Linux, and here with 4 arguments.
- Fix: On x86_64, reserve at least 4 slots (stack_args = MAX (argc, 4)), and use stack_args instead of argc for the slot of uc_link and for rbx.
- Run: `./run exceptions/uc_printf.c`
- Printed:

		BUG: printf with 1 argument: the child died with status 0xb when the function returned; expected: goes on at uc_link

## For asynchronous signals, the registers in ucontext_t aren't those of the interrupted code

- Line 1870, medium, ran on Windows.
- Problem: The context is captured in call_signal_handler() and unwound by only one frame, so rsp, rbx etc. are those of Cygwin's own code. Since the single-step change, the instruction pointer is an address in singlestep_handler(), too. So sampling profilers, and garbage collectors and unwinders that start from this context, get wrong data.
- Example: SIGALRM with SA_SIGINFO interrupts a loop 20 times. Actual: rip is never in the loop, but in cygwin1.dll, and rsp is about 7000 bytes too low. Expected: rip, rsp and rbx of the loop, as on Linux.
- Fix: Upstream's 6820ea1032db corrects rip, going by its code, but not the other registers. For these, unwind a second time if sigdelayed is the caller, as its unwind data describes all the registers that it has saved.
- Run: `./run exceptions/rip_profile.c`
- Printed:

		BUG: 0 of 20 signals had an instruction pointer in the loop at 0x100401199; the last one was 0x7ffb4b35f6d4; rbx right 0 times; rsp 0x7ffffb090, in the loop 0x7ffffcbb0

## During sigsuspend(), the handler runs with the old signal mask

- Line 1417, medium, ran on Windows.
- Problem: set_process_mask_delta() builds the handler's mask from the mask before sigsuspend(), not from the one that sigsuspend() has set. So signals that the program has just allowed are blocked while the handler runs, and if two are pending, only one is handled before sigsuspend() returns.
- Example: Block SIGUSR1 and SIGUSR2, call sigsuspend() with an empty mask, and send SIGUSR2 from the handler of SIGUSR1. Actual: SIGUSR2 stays pending. Expected: its handler runs at once, as on Linux.
- Fix: Compute newmask from `_my_tls.sigmask` instead of oldmask, and still return oldmask to be restored later. This fixed the handler's mask in a changed DLL.
- Run: `./run exceptions/sigsusp_mask.c`
- Printed:

		BUG: SIGUSR2 is blocked in the handler called by sigsuspend() with an empty mask, and its handler ran never; expected: not blocked, at once

## setcontext() and swapcontext() stall for 0.2 to 0.3 s if they unblock a pending signal

- Line 2131, medium, ran on Windows.
- Problem: Both are called without the usual wrapper, so incyg is 0 when set_signal_mask() waits for the signal thread. That thread sees us inside ntdll.dll, can't deliver the signal, and tries 100 times with pauses, while we wait for it. The signal isn't delivered by then, either.
- Example: Block SIGUSR1, raise it, and call setcontext() with a context whose mask doesn't block it, 20 times. Actual: 234 ms for each call, and 7 of 20 signals handled. Expected: no delay and 20 signals, as on Linux. Schedulers that switch threads with swapcontext() do this.
- Fix: In setcontext(), increment incyg around set_signal_mask(), and call `_my_tls.call_signal_handler()` before decrementing it again, as abort() does. (Tried.)
- Run: `./run exceptions/uc_stall.c`
- Printed:

		BUG: 20 calls of setcontext() took 233.5 ms each and delivered 7 of 20 signals

## gdb stops with SIGTRAP whenever a signal hits computing code

- Line 1038, medium, ran on Windows.
- Problem: interrupt_now() sets the trap flag of the thread. Under a debugger, the single step goes to the debugger first, which takes it for a breakpoint that nobody has set.
- Example: gdb -ex run on a program with setitimer() and a SIGALRM handler, with "handle SIGALRM nostop noprint pass". Actual: "received signal SIGTRAP" again and again. Expected: it runs to its end.
- Fix: If being_debugged(), don't set the trap flag, but redirect the thread directly with SetThreadContext(), as was done before the single step was added. Upstream's new code sets the flag, too.
- Run: `./run exceptions/gdb_prog.c && ./run exceptions/gdb_trap.sh`
- Printed:

		BUG: gdb stopped 3 times with SIGTRAP in a program without breakpoints, because SIGALRM hit computing code: Thread 1 "gdb_prog" received signal SIGTRAP, Trace/breakpoint trap.

## int3 and the trap flag end the process as a normal exit instead of SIGTRAP

- Line 803, medium, ran on Windows.
- Problem: exception::handle() doesn't know STATUS_BREAKPOINT and STATUS_SINGLE_STEP. So Windows ends the process with that code, which Cygwin reports as a normal exit, with code 3 or 4 after fork() and even 0 after exec. A handler of SIGTRAP isn't called.
- Example: asm ("int3") or `__builtin_debugtrap()` in a program started from a shell. Actual: exit status 0. Expected: the handler of SIGTRAP gets called, or the process is killed by SIGTRAP.
- Fix: Map both codes to SIGTRAP, with TRAP_BRKPT and TRAP_TRACE if they get defined. Advance Rip by 1 for int3, or a handler that returns gets called forever.
- Run: `./run exceptions/int3.c`
- Printed:

		BUG: wait status 0x0 after int3; expected: killed by SIGTRAP

## SIGCONT doesn't discard a pending SIGTSTP, so the process stops afterwards

- Line 1616, medium, ran on Windows.
- Problem: POSIX says that SIGCONT discards pending stop signals and that a stop signal discards a pending SIGCONT. sigpacket::process() does neither. So a process that had SIGTSTP blocked stops when it unblocks it, although it got SIGCONT later.
- Example: Block SIGTSTP, raise (SIGTSTP), raise (SIGCONT), unblock SIGTSTP. Actual: the process stops. Expected: it goes on, as on Linux.
- Fix: For SIGCONT, call sig_clear (..., false) for SIGTSTP, SIGTTIN, SIGTTOU and SIGSTOP, and for a stop signal, clear SIGCONT. The first part worked in a changed DLL.
- Run: `./run exceptions/cont_tstp.c`
- Printed:

		BUG: the process stopped, although it got SIGCONT after SIGTSTP

## Handlers set with sigset() don't interrupt system calls

- Line 1393, medium, ran on Windows.
- Problem: sigset() calls signal(), which sets SA_RESTART. But sigset() is the System V function, and glibc sets no flags there. So old programs that use it for timeouts wait forever.
- Example: sigset (SIGALRM, h); alarm (1); read() from an empty pipe. Actual: read() still waits after 3 s. Expected: it fails with EINTR after 1 s, as on Linux.
- Fix: In sigset(), call sigaction() with the handler, an empty sa_mask and sa_flags = 0 instead of signal().
- Run: `./run exceptions/sigset_restart.c`
- Printed:

		BUG: read() still waits 3 s after SIGALRM with a handler of sigset(); expected: EINTR

## sigwaitinfo() resets the handler of a signal with SA_RESETHAND

- Line 1079, low, ran on Windows.
- Problem: interrupt_setup() applies SA_RESETHAND when it arms the signal, also if a thread in sigwaitinfo() gets it and no handler is called. The next such signal then has its default action, which can kill the process.
- Example: SIGUSR1 with a handler and SA_RESETHAND is blocked and pending, then sigwaitinfo(). Actual: the action is SIG_DFL afterwards. Expected: the handler is still set.
- Fix: Skip the SA_RESETHAND step if the signal goes to a thread that waits in sigwait(), e.g. by passing a copy of the sigaction without that flag when issig_wait is set.
- Run: `./run exceptions/sigwait_reset.c`
- Printed:

		BUG: sigwaitinfo() = 30, and the handler is SIG_DFL afterwards

## error_start runs its command for faults that the program handles itself

- Line 825, low, ran on Windows.
- Problem: exception::handle() calls try_to_debug() for every fault, before it looks at whether the program has a handler. The documentation says that error_start runs its command when Cygwin encounters a fatal error. signal_exit() already does that for fatal ones.
- Example: CYGWIN=error_start:COMMAND, and a program that handles its SIGSEGV with siglongjmp(). Actual: the command starts, and the program waits for a debugger. Expected: the command isn't started.
- Fix: Only call try_to_debug() there if the handler of the signal is SIG_DFL or SIG_IGN, or if the signal is blocked.
- Run: `./run exceptions/handled.c > /dev/null; ./run exceptions/error_start.sh`
- Printed:

		BUG: error_start runs its command for a SIGSEGV that the program handles; expected: only for fatal errors

## cygwin_stackdump() leaves a closed handle as standard error; messages then go into another file

- Line 445, low, ran on Windows.
- Problem: open_stackdumpfile() makes the dump file the standard error of Windows, and dumpstack() closes it without restoring the old one. If the process goes on, the next file that it opens can get the same handle value, and Cygwin's own messages are written into it.
- Example: With a core size limit of 1000, call cygwin_stackdump(), open a file, and run a child that fails with STATUS_DLL_NOT_FOUND. Actual: the error message is in the program's file. Expected: it goes to stderr.
- Fix: Remember GetStdHandle (STD_ERROR_HANDLE) before replacing it, and set it again before NtClose (h).
- Run: `./run exceptions/stackdump_stderr.c`
- Printed:

		BUG: the program's file has the handle of the standard error, and contains 'dataC:/b/exceptions/test/stackdump_stderr.exe: error while loading sha'

## uc_stack in the context of a handler has the wrong address and a negative size

- Line 1888, low, ran on Windows.
- Problem: If the handler doesn't run on the alternate stack, ss_sp is set to the upper end of the stack instead of the lower one, and ss_size is computed the wrong way round, so it is a huge number.
- Example: A SA_SIGINFO handler reads ucontext_t::uc_stack. Actual: ss_sp = 0x800000000, ss_size = 0xffffffffffe00000. Expected: 0x7ffe00000 and 0x200000.
- Fix: Set ss_sp to DeallocationStack, or to StackLimit if that is NULL, and ss_size to StackBase - ss_sp. (Tried.)
- Run: `./run exceptions/uc_stack.c`
- Printed:

		BUG: uc_stack.ss_sp = 0x800000000, ss_size = 0xffffffffffe00000; a local variable is at 0x7ffffcc3c; expected: ss_sp <= variable < ss_sp + ss_size

## Stopping by SIGTSTP overwrites the program's sa_mask and sa_flags of that signal

- Line 1736, low, ran on Windows.
- Problem: thissig is a reference to global_sigs[si.si_signo]. So "thissig = global_sigs[SIGSTOP]" doesn't select another entry, but copies that of SIGSTOP over the program's entry for SIGTSTP, SIGTTIN or SIGTTOU.
- Example: sigaction (SIGTSTP) with SIG_DFL, a mask and SA_ONSTACK, then stop and continue, then ask for the action. Actual: mask and flag are gone. Expected: unchanged.
- Fix: Make thissig a pointer, and let it point to global_sigs[SIGSTOP] there.
- Run: `./run exceptions/tstp_flags.c`
- Printed:

		BUG: after the stop, sa_mask has SIGUSR2: 0, sa_flags has SA_ONSTACK: 0; expected: 1, 1

## sighold(0), sigrelse(0), sigignore(0) and sigset(0) succeed instead of failing with EINVAL

- Line 1336, low, ran on Windows.
- Problem: The range checks use "sig < 0", but 0 isn't a signal, either. sigaddset(), sigdelset() and signal() then refuse it, but their results are ignored.
- Example: sighold (0). Actual: 0. Expected: -1 with EINVAL. sigset (0, h) returns SIG_HOLD instead of SIG_ERR.
- Fix: Check "sig <= 0" in sighold(), sigrelse() and sigset(); sigignore() calls sigset().
- Run: `./run exceptions/sighold0.c`
- Printed:

		BUG: sighold (0) = 0, errno 22; expected: -1, EINVAL (22)

## si_code of SIGSEGV for addresses outside user space comes from an uninitialized variable

- Line 761, low, ran on Windows.
- Problem: VirtualQuery() fails for addresses that no program can have, and its result isn't checked. So m.State is whatever was on the stack, and si_code nearly always becomes SEGV_ACCERR.
- Example: Read from 0xffff900000000000 with a SA_SIGINFO handler. Actual: si_code is SEGV_ACCERR. Expected: SEGV_MAPERR, as on Linux.
- Fix: Initialize m.State with MEM_FREE before calling VirtualQuery(). (Tried.)
- Run: `./run exceptions/segv_code.c`
- Printed:

		BUG: si_code = 24 for 0xffff900000000000; expected: SEGV_MAPERR (23), got SEGV_ACCERR

## What else was checked

I read the whole file with its helpers, callers, scripts/gendef and upstream's changes, ran a program or script for every bug with the unchanged DLL, compared nearly all with Linux, and tried most of the fixes in a changed DLL. These suspicions turned out to be wrong or harmless: pending signals of exited threads and deleted timers, repeated stack overflows, core dumps of programs with spaces in their names, and an overflow in prettyprint_va(), because Cygwin refuses such long names. Found on the way, but the cause is in signal.cc: if another signal with a handler arrives during sigwait(), its handler never runs, and the process can't even be killed with SIGKILL (exceptions/sigwait_spin.c). I didn't check Ctrl+C and logoff in consoles or the parts for aarch64, and only mention here that many signals for a computing thread sometimes cause pauses of 0.3 s, which upstream's 1dfe9f03d4b5 fixes.
