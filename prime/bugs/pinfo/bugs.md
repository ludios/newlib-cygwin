# Bugs found in winsup/cygwin/pinfo.cc

[README.md](../README.md) explains this.

## SIGCHLD handlers get a wrong si_status: the raw wait status, or 0 for stopped children

- Line 1286, high, ran on Windows.
- Problem: proc_waiter() stores vchild->exitcode in si.si_status. That is the whole wait status plus the internal flag EXITCODE_SET (0x8000000). For stopped children it sets nothing, so the program sees 0. POSIX and Linux want the exit value for CLD_EXITED, and the signal number otherwise.
- Example: Handler with SA_SIGINFO for SIGCHLD; the child calls `_exit` (3). info->si_status is 0x8000300, expected 3. After SIGKILL it is 0x8000009, expected 9. After SIGSTOP it is 0, expected SIGSTOP. By reading the code, sigwaitinfo() and signalfd's ssi_status get the same value.
- Fix: Set si_status to WEXITSTATUS (vchild->exitcode) if WIFEXITED, else to WTERMSIG (vchild->exitcode), and to buf (the signal) when the child stops. (Tried.)
- Run: `./run pinfo/sistatus.c`
- Printed:

		BUG _exit (3): si_code 28, si_status 134218496 (0x8000300); expected si_code 28, si_status 3

## A child forked while the parent gets a signal has that signal blocked afterwards

- Line 1312, high, ran on Windows. The list has it at winsup/cygwin/sigproc.cc:1629, because [that file](../sigproc/bugs.md) has the same bug.
- Problem: The cause is in cygtls.cc: `_cygtls::fixup_after_fork()` drops the parent's pending handler (current_sig), but keeps deltamask, which holds the signal and its sa_mask. sigpacket::process() treats the signals in deltamask as blocked. So the SIGCHLDs that proc_waiter() sends in the new child stay pending, until a handler for some other signal runs there. Upstream commit 364226a4caaa (2025-06) added that check of deltamask.
- Example: A parent with a SIGCHLD handler calls fork() just when another child of it ends. The new child forks a child of its own, which ends: its handler is not called within 1 s, and not even after raise (SIGCHLD). Expected: called once, and twice after raise().
- Fix: In `_cygtls::fixup_after_fork()` in cygtls.cc, also set deltamask = 0 where it resets current_sig. Tested with a changed DLL: the program then prints only the expected numbers.
- Run: `./run pinfo/forksig.c`
- Printed:

		BUG SIGCHLD in the parent during fork(): the child got 0 SIGCHLD of its own child within 1 s, expected 1; 0 after raise (SIGCHLD), expected 2

## waitpid() hangs with WCONTINUED, and with WUNTRACED if SA_NOCLDSTOP is set

- Line 1294, medium, ran on Windows. The list has it at winsup/cygwin/sigproc.cc:338, because [that file](../sigproc/bugs.md) has the same bug.
- Problem: Only the SIGCHLD that proc_waiter() sends makes a waiting waitpid() look at the children again. For a continued child, and for a stopped one if SA_NOCLDSTOP is set, proc_waiter() just does "continue", so nothing wakes up waitpid(). For the same reason, SIGCHLD with CLD_CONTINUED is never sent.
- Example: The parent waits in waitpid (pid, &status, WCONTINUED) and the stopped child gets SIGCONT; or it has set SA_NOCLDSTOP for SIGCHLD and waits with WUNTRACED, and the child gets SIGSTOP. In both cases waitpid() doesn't return. On Linux it returns at once.
- Fix: Handle SIGCONT like the stop signals, with si_code CLD_CONTINUED. If SA_NOCLDSTOP is set, call proc_subproc (PROC_CLEARWAIT, 0) before the "continue". Tested with a changed DLL. handle_SIGCONT() in exceptions.cc also sometimes clears stopsig too late, so that the state is lost (contpoll.c: 3 of 20).
- Run: `T=60 ./run pinfo/nocldstop.c`
- Printed:

		BUG WUNTRACED with SA_NOCLDSTOP: waitpid() didn't return within 5 s / BUG WCONTINUED: waitpid() didn't return within 5 s

## Reading /proc/PID/environ can hang the other program for good, and SIGKILL doesn't end it

- Line 785, medium, ran on Windows.
- Problem: For PICOM_ENVIRON, a thread in the target process walks through environ and its strings twice, without protection, while the program may change them. If the memory is gone, the thread faults again and again while it holds lock_process, which is also the lock of the descriptor table, so the process can't even exit. If only the lengths change between the two passes, the reader waits for 1 s and gets nothing.
- Example: A program with one thread sets environ to a new large array and frees the old one, in a loop, and another program reads its /proc/PID/environ. After about 10 reads it hangs, and kill -9 has no effect. With setenv() in a loop instead, 10 of 23 reads returned nothing. On Linux, over a million reads all work.
- Fix: Copy the environment into one buffer within `__try/__except` (which also bounds the length), then send the size of the copy and the copy. Send 0 after a fault.
- Run: `T=60 ./run pinfo/environrace.c`
- Printed:

		BUG a program that calls environ = new; free (old) in a loop: 10 reads of /proc/211/environ, 10 got nothing; the program hangs, and SIGKILL doesn't kill it

## open() of a terminal by a process that isn't a session leader sets its session to 0

- Line 585, medium, ran on Windows.
- Problem: `_pinfo::set_ctty()` makes a terminal without a session the controlling terminal of any process that has none, not only of a session leader. It then sets sid = tc.getsid (), which is still 0. If the process leads its process group, that group also becomes the terminal's foreground group.
- Example: A daemon (fork, setsid, fork) calls posix_openpt() and opens the slave without O_NOCTTY. getsid (0) is 0 afterwards, open ("/dev/tty") succeeds, and a Ctrl+C written to the master sends SIGINT to the daemon itself if it is a process group leader. On Linux, nothing of this happens.
- Fix: Add "&& (sid == pid || tc.getsid ())" to the condition in line 536, so that only a session leader can take a terminal that has no session. (Tried.)
- Run: `./run pinfo/sidzero.c`
- Printed:

		BUG process group leader: getsid(0) was 1827, is 0; open("/dev/tty") succeeds; SIGINT from the terminal: 1, SIGHUP: 0; expected: same, fails, 0, 0

## A Windows program that ends with exit (-1) gets exit status 127 instead of 255

- Line 180, medium, ran on Windows.
- Problem: set_exit_code() takes every exit code from 0xc0000000 up for an NTSTATUS error, and status_exit() turns the ones it doesn't know into 127. But -1, -2 and so on are 0xffffffff, 0xfffffffe..., and no NTSTATUS codes. So the shell sees 127, which means "command not found".
- Example: cmd /c "exit -1"; echo $? prints 127. Expected 255, the low byte, as for all other exit codes of Windows programs, and as exit (-1) gives on Linux.
- Fix: Only call status_exit() for real NTSTATUS errors, e.g. if ((x & 0xf0000000) == 0xc0000000). (Tried.)
- Run: `./run pinfo/exitcode.c`
- Printed:

		BUG exit -1 (0xffffffff): WIFEXITED 1, WEXITSTATUS 127, WTERMSIG 0; expected 255

## Reading /proc/PID/environ of a Windows program applies its CYGWIN options to the reader

- Line 1207, medium, ran on Windows.
- Problem: `_pinfo::environ()` converts the environment of a native program with win32env_to_cygenv() from environ.cc, which is meant for the process's own environment. That function calls parse_options() for a CYGWIN variable, which changes the global options of the reading process. It also adds a TERM variable to the output if the other program has none.
- Example: A native program runs with CYGWIN=winsymlinks:lnk. Another program reads its /proc/PID/environ, and from then on its own symlink() calls make .lnk files. Expected: no side effect. For a program without TERM, the file shows TERM=xterm-256color.
- Fix: Don't use win32env_to_cygenv() here: convert the block directly with sys_wcstombs_no_path() into the result buffer. Or make that function skip parse_options() and TERM if posify is false.
- Run: `T=60 ./run pinfo/environopt.c`
- Printed:

		BUG symlink() makes a .lnk file: no before reading /proc/252/environ (668 bytes), yes afterwards

## Each read of /proc/PID/environ of a Windows program leaks about 190 KiB

- Line 1204, medium, ran on Windows.
- Problem: `_pinfo::environ()` never frees envblock, which is as large as the rest of the memory region that contains the environment. Nor does it free the array and the strings from win32env_to_cygenv(). envblock is in the cygheap, which each fork() and exec() copies to the child.
- Example: Read /proc/PID/environ of a native program 1000 times, as a process monitor would: the cygheap has grown by 189 MiB, and the heap by 1.9 MiB. Expected: no growth.
- Fix: cfree (envblock) after the conversion, and free the strings and the array after copying them. If the block is converted directly into the result, only envblock has to be freed.
- Run: `T=60 ./run pinfo/environopt.c`
- Printed:

		BUG reading it 1000 times: 189440 KiB more in the cygheap, 1937 KiB more in the heap

## cygwin_internal (CW_GETPINFO, pid) leaks about 64 KiB per running Cygwin process

- Line 1658, medium, ran on Windows.
- Problem: winpids::set() fills the list again without releasing the old entries, and add() overwrites them with zeros. Each entry is a malloc()ed copy of a `_pinfo` of about 64 KiB. fillout_pinfo() in external.cc calls set() each time a single process is asked for, with CW_GETPINFO or CW_GETPINFO_FULL.
- Example: Call cygwin_internal (CW_GETPINFO, pid) 200 times while 6 Cygwin processes run: 76 MB more memory is in use. Expected: none.
- Fix: Call release () and set npids = 0 at the start of winpids::set(). (Tried.)
- Run: `./run pinfo/getpinfo.c`
- Printed:

		BUG 200 * CW_GETPINFO of one process: 76069 KiB more memory in use, expected about 0

## wait4(), RUSAGE_CHILDREN and "time" report no CPU time for Windows programs

- Line 194, medium, ran on Windows.
- Problem: Only pinfo::exit() adds the CPU time of a process to its rusage_self, and a native program never calls that. maybe_set_exit_code_from_windows() waits for such a program and has its handle, but only asks for the exit code. By reading the code, the same happens to a Cygwin process that is ended with TerminateProcess().
- Example: fork(), exec() of cmd.exe with a loop that keeps the CPU busy for 0.86 s, then wait4 (pid, &status, 0, &usage): user and system time are 0.000 s. Expected: about 0.8 s.
- Fix: After the WaitForSingleObject() there, call fill_rusage (&r, hProcess) and add_rusage (&self->rusage_self, &r). Tested with a changed DLL: 1.123 s for a loop of 1.12 s.
- Run: `./run pinfo/nativetime.c`
- Printed:

		BUG a busy loop of cmd.exe for 0.86 s (status 0): wait4() says 0.000 s of CPU time, RUSAGE_CHILDREN 0.000 s

## SA_NOCLDSTOP has no effect anymore after fork()

- Line 1294, medium, ran on Windows.
- Problem: proc_waiter() doesn't look at the flags of the SIGCHLD action, but at PID_NOCLDSTOP in the process's own `_pinfo`, which only sigaction() sets. A forked child has a new `_pinfo` without this flag, though it inherits the action with SA_NOCLDSTOP.
- Example: Call sigaction (SIGCHLD, ...) with a handler and SA_NOCLDSTOP, then fork(). In the child, fork() again and stop that process: the child's handler is called once. Expected: not called, as on Linux, and as in the first process.
- Fix: Test global_sigs[SIGCHLD].sa_flags & SA_NOCLDSTOP instead of the process flag, as the FIXME in that line already suggests. (Tried.)
- Run: `./run pinfo/noclinherit.c`
- Printed:

		BUG after fork(): 1 SIGCHLD, expected 0

## /proc/PID/cmdline of a Windows program splits quoted arguments and lacks the last \0

- Line 1149, low, ran on Windows.
- Problem: `_pinfo::cmdline()` replaces the spaces of a native program's command line by \0, but ignores that `\"` doesn't end a quoted argument, and keeps the quotes and backslashes that Cygwin has added. The size also leaves out the final \0, so readers that expect one after each argument miss the last one.
- Example: Start powershell.exe with the arguments '"y z"' (with the quotes), an empty one and 'last'. The file contains `"\"y|z\""`|""|last, where | is \0, and no \0 at the end. Expected: "y z"||last|. (native.c shows the missing \0.)
- Fix: Split the line by the usual rules for `\"` and quotes, drop the quotes while copying, and count the \0 after the last argument in n.
- Run: `./run pinfo/nativecmd.c`
- Printed:

		BUG argument 5 is <"\"y>, expected <"y z">

## /proc/PID/status of a Windows program shows the signal masks of the reading process

- Line 1043, low, ran on Windows. The list has it at winsup/cygwin/fhandler/process.cc:1312, because [that file](../fhandler-process/bugs.md) has the same bug.
- Problem: `_pinfo::siginfo()` treats a process with PID_NOTCYGWIN like the process itself, and returns the reader's own pending, blocked and ignored signals. So SigPnd, SigBlk and SigIgn in the file belong to the wrong process.
- Example: Start ping.exe, ignore SIGUSR2 in the reading program, and read /proc/PID/status of ping: SigIgn has the bit of SIGUSR2. Ignore SIGUSR1 instead: now it has that bit. Expected: it doesn't depend on the reader.
- Fix: Call commune_process_siginfo() only if pid == myself->pid, and return empty sets for PID_NOTCYGWIN.
- Run: `T=60 ./run pinfo/native.c`
- Printed:

		BUG SigIgn in status: 40000000 and 20000000 after this process changed its own signals

## Zombies are missing in /proc, and so in ps

- Line 1605, low, ran on Windows.
- Problem: winpids::enum_processes() finds processes by their "winpid.N" links, which only the process itself keeps open, so a link is gone as soon as the process ends. The section "cygpid.N" stays until the parent calls wait(). ps and /proc/PID/stat have code for zombies, but the list never contains one.
- Example: fork() a child that exits, don't wait for it, and read the directory /proc: the child isn't there, though stat ("/proc/PID") and kill (pid, 0) still succeed. On Linux it is listed.
- Fix: Look for the "cygpid.N" sections in that directory instead, and open each `_pinfo` by its Cygwin PID. (killpg() fails because kill_pgrp() in signal.cc skips zombies, too.)
- Run: `./run pinfo/zombie.c`
- Printed:

		BUG zombie after fork(): readdir("/proc") doesn't find it; stat() 0, kill() 0, killpg() -1; expected: finds, 0, 0, 0

## Listing processes with CW_GETPINFO_FULL uses at least 65 KiB more memory each time

- Line 1621, low, ran on Windows.
- Problem: enum_processes (true) adds 200 entries to the static size szprocs in the first round of its loop in every call, not only if the buffer was too small. So realloc() makes the buffer larger with each list, without limit.
- Example: List all processes 200 times with cygwin_internal (CW_GETPINFO_FULL, pid | CW_NEXTPID), like ps does once: 13 to 39 MB more memory is in use. Expected: no growth.
- Fix: Make the buffer larger only the first time and after STATUS_INFO_LENGTH_MISMATCH. (Tried.)
- Run: `./run pinfo/getpinfo.c`
- Printed:

		BUG 200 lists with CW_GETPINFO_FULL: 13125 KiB more memory in use, expected about 0

## After exec(), a process closes an uninitialized handle for each child from before

- Line 503, low, ran on Windows. The list has it at winsup/cygwin/sigproc.cc:1088, because [that file](../sigproc/bugs.md) has the same bug.
- Problem: The constructor pinfo (HANDLE, pinfo_minimal&, pid_t), which takes over the children after exec(), doesn't initialize winpid_hdl. When such a child is reaped, pinfo::release() calls NtClose() with what happened to be on the stack. In the current build that was always 0x800000000, which isn't a handle, so it only causes an exception under a debugger or strace; another value could be a valid handle.
- Example: fork() 3 children, exec() another Cygwin program, and wait() for them there. Under strace, each wait() shows an exception c0000008 (invalid handle). Expected: none.
- Fix: Add winpid_hdl (NULL) to the initializers of that constructor. (Tried.)
- Run: `./run pinfo/reattach.c; ./run pinfo/reattach.sh`
- Printed:

		BUG 3 times an invalid handle was closed, expected 0

## What else was checked

I read all of pinfo.cc and pinfo.h, and the parts of sigproc.cc, spawn.cc, exceptions.cc, external.cc, process.cc and environ.cc that they work with; every bug was shown with the unchanged DLL, and the programs that Linux can run show the expected behaviour there. These suspicions turned out wrong: listing /proc/PID/fd while descriptors change (commune_process() holds the lock of the descriptor table), a deadlock between reading /proc/PID/status and SIGKILL (2837 tries), a stack overflow with very many arguments (exec() refuses them first), and a second session on the same terminal. The second bug in the list needs its fix in cygtls.cc, and the one about CYGWIN options comes from win32env_to_cygenv() in environ.cc. I couldn't settle whether the handles that both sig_send() and commune_request() close after a failed request ever hurt another thread; that needs two unlucky moments at once, so I didn't report it.
