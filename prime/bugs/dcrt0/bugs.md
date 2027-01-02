# Bugs found in winsup/cygwin/dcrt0.cc

[README.md](../README.md) explains this.

## An argument with an unmatched { from a Windows program is cut off there

- Line 267, medium, ran on Windows. The list has it at winsup/cygwin/glob.cc:351, because [that file](../glob/bugs.md) has the same bug.
- Problem: globify() calls glob() with GLOB_BRACE. If a { has no matching }, globexp2() in glob.cc (line 351) globs patbuf, which only holds the part before the brace, instead of the whole pattern. So the rest of the argument is lost.
- Example: From cmd.exe or Python: `sed.exe s/{/x/ f`. The program gets `s/`; expected `s/{/x/`.
- Fix: In glob.cc, globexp2() should call glob0 (pattern, ...) instead of glob0 (patbuf, ...) there, as FreeBSD's current version does.
- Run: `./run dcrt0/brace.c`
- Printed:

		BUG: command line: p s/{/x/ f -> [p][s/][f], expected [p][s/{/x/][f]

## No SIGHUP for the foreground process group when a session leader exits

- Line 1184, medium, ran on Windows.
- Problem: do_exit() first calls close_all_files(), whose close_ctty() sets the session of the terminal to 0 since commit 25c4ad6ea52f (2022). So the later test `tp->getsid () == myself->sid` is always false for the session leader, and nobody gets the signal.
- Example: A session leader on a pty starts a job in its own process group, puts it into the foreground with tcsetpgrp(), and exits. On Linux, the job gets SIGHUP at once; on Cygwin it gets nothing and keeps running.
- Fix: In do_exit(), find out before close_all_files() whether the session of the terminal is our own, and use that result for the SIGHUP. (Tried.)
- Run: `./run dcrt0/hangup.c`
- Printed:

		BUG: the foreground job got no SIGHUP within 5 s after the session leader exited, expected one

## fork() fails on an alternate signal stack and on a makecontext() stack

- Line 415, medium, ran on Windows.
- Problem: frok::parent() in fork.cc takes the current stack pointer as the lower end of the thread's stack. If that is in other memory, alloc_stack() in the child computes a nonsense size, VirtualAlloc() fails, and the child dies with "can't commit memory for stack".
- Example: Call fork() in a signal handler with SA_ONSTACK whose sigaltstack() memory is from malloc(), or in a coroutine made with makecontext(). It returns -1 with EAGAIN and prints two error messages; on Linux it works.
- Fix: In fork.cc, if the stack pointer isn't between StackLimit and StackBase of the TEB, use StackLimit for ch.stacklimit and as the start of the copied stack. The other stack is in the heap, data or mmap() memory, which fork() copies anyway.
- Run: `./run dcrt0/altfork.c`
- Printed:

		BUG: fork() on an alternate signal stack = -1 (Resource temporarily unavailable), status of the child 0x0, expected a child that exits with 7

## After cygwin_dll_init(), open() etc. fail with EFAULT and the main thread gets no signals

- Line 1067, medium, ran on Windows.
- Problem: `_cygtls::call2()` in cygtls.cc calls remove() when dll_crt0_1() returns, though the thread of a Windows program that has loaded the DLL with LoadLibrary() goes on. remove() destroys the heap of the path buffers, but their pointers stay, so functions that take a path touch freed memory. It also takes the thread off the list that signals are delivered to. Besides, dll_crt0_1() returns at line 965 without decrementing incyg, so signals would still not interrupt the program's own code.
- Example: A Windows program calls LoadLibrary ("cygwin1.dll"), cygwin_dll_init() and open ("/dev/null", O_RDONLY). That returns -1 with errno 14 (EFAULT); expected a descriptor. access ("/", F_OK) fails, too.
- Fix: In `_cygtls::call2()`, return before remove() if func is dll_crt0_1, and decrement `_my_tls.incyg` before the `return` for dynamically_loaded in dll_crt0_1(). With both changes, and the signal thread started, paths and signals worked in my tests.
- Run: `CC_ARGS="-nostdlib -Wl,-e,start -lkernel32 -luser32 -lgcc" ./run dcrt0/dynload.c`
- Printed:

		BUG: open ("/dev/null", O_RDONLY) = -1, errno 14, expected a descriptor

## A Cygwin program dies at startup if a Windows launcher passes on its STARTUPINFO

- Line 521, medium, ran on Windows.
- Problem: Launchers such as those that pip makes call CreateProcess() with the STARTUPINFO they got from GetStartupInfo(). If Cygwin started the launcher, lpReserved2 still holds Cygwin's child_info for the launcher. get_cygwin_startup_info() trusts it, so the new process tries to copy the cygheap through a handle that it doesn't have, and dies.
- Example: bash starts a Windows program, which calls GetStartupInfo (&si) and CreateProcess ("true.exe", ..., &si, &pi). true.exe exits with 0xC0000142 after "child_copy: cygheap read copy failed"; expected 0, as it is with cbReserved2 = 0.
- Fix: In get_cygwin_startup_info(), ignore a child_info of type `_CH_SPAWN` or `_CH_EXEC` if its parent_winpid isn't the real parent of the process (InheritedFromUniqueProcessId of ProcessBasicInformation).
- Run: `CC_ARGS="-nostdlib -Wl,-e,start -lkernel32 -luser32 -lgcc" ./run dcrt0/launcher.c`
- Printed:

		BUG: with the STARTUPINFO from GetStartupInfo(), true.exe exits with 0xc0000142, expected 0

## Stopped jobs stay stopped forever when their shell exits

- Line 1162, medium, ran on Windows.
- Problem: POSIX wants SIGHUP and SIGCONT for each process group with a stopped process that becomes orphaned by an exit. do_exit() only looks at the exiting process's own group, and only if it leads it, but never at the groups of its children. Conversely, it kills a stopped child in a session leader's own group, which Linux leaves alone, as that group was orphaned before.
- Example: A shell that leads a session starts a job in its own process group, the job stops itself with SIGSTOP, and the shell exits. On Linux, SIGHUP and SIGCONT end the job; on Cygwin it still exists after 5 s and nobody continues it.
- Fix: In do_exit(), for each other process group of a child in the same session, check whether any member still has a parent in another group of that session. If not, and a member is stopped, send SIGHUP and SIGCONT to the group.
- Run: `./run dcrt0/orphan.c`
- Printed:

		BUG: the stopped job still exists 5 s after its shell exited, expected SIGHUP and SIGCONT to end it

## `__argv` and program_invocation_name point to freed stack after cygwin_dll_init()

- Line 908, low, ran on Windows.
- Problem: dll_crt0_1() puts the command line into memory from alloca(), and `__argv` points into it. In a program that has loaded the DLL with LoadLibrary(), the function returns, so the strings get overwritten. That affects /proc/PID/cmdline, and, if the program was started without a path, also program_invocation_name and program_invocation_short_name, which error messages use.
- Example: Start a Windows program with the command line `dynargv a b`, let it call LoadLibrary ("cygwin1.dll") and cygwin_dll_init(), then a function with a large stack frame. program_invocation_name is what that function wrote; expected "dynargv".
- Fix: Use malloc() instead of alloca() for `line` if dynamically_loaded is set.
- Run: `CC_ARGS="-nostdlib -Wl,-e,start -lkernel32 -luser32 -lgcc" ./run dcrt0/dynargv.c`
- Printed:

		BUG: program_invocation_name is "XXXXXXXXXX", expected "dynargv"

## A program hangs before main() if its command line is blank

- Line 918, low, ran on Windows.
- Problem: If the command line has only separators, build_argv() leaves `__argv` at NULL, and the next statement reads `__argv[0]`. Cygwin isn't initialized yet, so the exception doesn't end the process, which hangs in the exception handler instead. Windows' own C library copes with such a command line.
- Example: CreateProcessA (`"C:\\...\\prog.exe"`, " ", ...) for a Cygwin program. It hangs; expected it to run with argc 1.
- Fix: If build_argv() found no argument, make an `__argv` with the name of the program (global_progname) as its only element.
- Run: `./run dcrt0/blank.c`
- Printed:

		BUG: with a command line of one space, the program hung before main(), expected it to run

## What else was checked

I read all of dcrt0.cc and the code it relies on (glob.cc, cygtls.cc, fork.cc, spawn.cc, cygthread.cc), and ran a program for every bug with the unchanged DLL. Not bugs: removing .exe from argv[0] is deliberate (2002), treating ' as a quote in arguments from Windows programs looks deliberate, fork() from deep stacks, own pthread stacks and nonzero guard sizes works, and the overflow of the 4096-byte buffer in vapi_fatal() did no visible harm. Too rare for a report of their own: a Windows program started with spawn (`_P_NOWAIT`) that loads the DLL after its Cygwin parent has ended dies with a fatal error, and a forked child loses raised x87 exception flags. Seen in other files: pthread_create() fails with EAGAIN if the guard size is 0 (probably the VirtualAlloc() of 0 bytes at create_posix_thread.cc:343, not confirmed), and a program dies silently if a signal handler on a static sigaltstack() calls fork(), probably because Windows' stack probing runs past the real stack.
