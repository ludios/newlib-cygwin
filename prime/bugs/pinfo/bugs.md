# Bugs found in winsup/cygwin/pinfo.cc

[README.md](../README.md) explains this.

## waitpid() hangs with WCONTINUED, and with WUNTRACED if SA_NOCLDSTOP is set

- Line 1294, medium, ran on Windows. The list has it at winsup/cygwin/sigproc.cc:338, because [that file](../sigproc/bugs.md) has the same bug.
- Problem: Only the SIGCHLD that proc_waiter() sends makes a waiting waitpid() look at the children again. For a continued child, and for a stopped one if SA_NOCLDSTOP is set, proc_waiter() just does "continue", so nothing wakes up waitpid(). For the same reason, SIGCHLD with CLD_CONTINUED is never sent.
- Example: The parent waits in waitpid (pid, &status, WCONTINUED) and the stopped child gets SIGCONT; or it has set SA_NOCLDSTOP for SIGCHLD and waits with WUNTRACED, and the child gets SIGSTOP. In both cases waitpid() doesn't return. On Linux it returns at once.
- Fix: Handle SIGCONT like the stop signals, with si_code CLD_CONTINUED. If SA_NOCLDSTOP is set, call proc_subproc (PROC_CLEARWAIT, 0) before the "continue". Tested with a changed DLL. handle_SIGCONT() in exceptions.cc also sometimes clears stopsig too late, so that the state is lost (contpoll.c: 3 of 20).
- Run: `T=60 ./run pinfo/nocldstop.c`
- Printed:

		BUG WUNTRACED with SA_NOCLDSTOP: waitpid() didn't return within 5 s / BUG WCONTINUED: waitpid() didn't return within 5 s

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
