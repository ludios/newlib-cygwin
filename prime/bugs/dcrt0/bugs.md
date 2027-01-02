# Bugs found in winsup/cygwin/dcrt0.cc

[README.md](../README.md) explains this.

## globify() overflows a stack buffer for an unquoted DOS path with a wildcard

- Line 223, high, ran on Windows.
- Problem: The buffer `pattern` only gets extra space if the argument contains quotes, but for DOS paths the loop below also doubles each backslash outside of quotes. So it writes one byte per backslash past the end, less up to 15 bytes of rounding. What follows on the stack is the command line that is being split, so earlier arguments, including argv[0], silently change.
- Example: A Windows program or cmd.exe runs `p a C:\1\2\3\4\55\*`. argv[1] becomes `\\*` and argv[0] becomes `55//*`; expected `a` and `p`. With 16 or more backslashes it always happens, with fewer it depends on the length.
- Fix: Make room for the doubled backslashes, e.g. always allocate (dos_spec + 2) * strlen (word) + 1 bytes, or set n also if dos_spec is set.
- Run: `./run dcrt0/dospath.c`
- Printed:

		BUG: command line: p a C:\1\2\3\4\55\* -> [55//*][\\*][C:\1\2\3\4\55\*], expected [p][a][C:\1\2\3\4\55\*]

## build_argv() doesn't understand `\"` outside of quotes, so arguments from Windows programs get mangled

- Line 319, high, ran on Windows.
- Problem: Python's subprocess, Go and Rust only put quotes around an argument that has a space or a tab, and write a quote in any other argument as `\"`. The scanner takes that quote as the start of a quoted string, which swallows the following arguments. With CYGWIN=noglob, quoted() doesn't know `\"` inside quotes either, and newlines, which Python doesn't quote, separate arguments.
- Example: Python on Windows runs subprocess.run ([PROGRAM, '-d', '{"a":1}', 'url']), which gives the command line `p -d {\"a\":1} url`. The program gets `-d` and one empty argument; expected `-d`, `{"a":1}` and `url`. With CYGWIN=noglob, `"say \"hello\" now"` becomes `say \hello\ now`.
- Fix: Let build_argv() and quoted() treat a backslash before a double quote as Windows' own parser does, also outside of quotes and if winshell is false, and let globify() turn it into a plain quote. Only space and tab should separate arguments outside of @files.
- Run: `./run dcrt0/quotes.c`
- Printed:

		BUG: command line: p -d {\"a\":1} url -> [p][-d][], expected [p][-d][{"a":1}][url]

## Escaped quotes get lost in a quoted argument that begins with a drive letter

- Line 240, medium, ran on Windows.
- Problem: quoted() knows that `\"` inside of quotes is a literal quote. But if the argument begins like a DOS path, globify() treats no backslash as an escape, so it takes that quote as the end of the quoted string, removes it and keeps the backslash.
- Example: Python on Windows runs subprocess.run (['bash', '-c', 'C:/x/prog.exe "my file"']), i.e. `bash -c "C:/x/prog.exe \"my file\""`. bash gets `C:/x/prog.exe \my file\`; expected `C:/x/prog.exe "my file"`. Without `C:/x/` it works.
- Fix: In the loop over a quoted string, skip the backslash if s[1] == quote also if dos_spec is set (but not if s[1] is a backslash).
- Run: `./run dcrt0/drivequotes.c`
- Printed:

		BUG: command line: bash -c "C:/x/prog.exe \"my file\"" -> [bash][-c][C:/x/prog.exe \my file\], expected [bash][-c][C:/x/prog.exe "my file"]

## Quoted arguments from Windows programs are silently cut after about 8 KB

- Line 267, medium, ran on Windows. The list has it at winsup/cygwin/glob.cc:257, because [that file](../glob/bugs.md) has the same bug.
- Problem: globify() sends every argument with quotes through glob(), which is only needed to remove the quotes. glob() in glob.cc copies the pattern into an array of 8192 characters, and ignores the rest without an error.
- Example: A Windows program starts a Cygwin program with a quoted argument of 16000 bytes, e.g. bash -c "LONG SCRIPT". The program gets 8186 bytes; expected 16000. Windows allows command lines of 32767 characters.
- Fix: In globify(), remove the quotes without calling glob() if the argument has no special characters outside of quotes. In glob.cc, glob() should return GLOB_NOSPACE if the pattern doesn't fit.
- Run: `./run dcrt0/longarg.c`
- Printed:

		BUG: quoted argument of 16000 bytes -> exit code 0x0, the program got 8186 bytes

## An argument with an unmatched { from a Windows program is cut off there

- Line 267, medium, ran on Windows. The list has it at winsup/cygwin/glob.cc:351, because [that file](../glob/bugs.md) has the same bug.
- Problem: globify() calls glob() with GLOB_BRACE. If a { has no matching }, globexp2() in glob.cc (line 351) globs patbuf, which only holds the part before the brace, instead of the whole pattern. So the rest of the argument is lost.
- Example: From cmd.exe or Python: `sed.exe s/{/x/ f`. The program gets `s/`; expected `s/{/x/`.
- Fix: In glob.cc, globexp2() should call glob0 (pattern, ...) instead of glob0 (patbuf, ...) there, as FreeBSD's current version does.
- Run: `./run dcrt0/brace.c`
- Printed:

		BUG: command line: p s/{/x/ f -> [p][s/][f], expected [p][s/{/x/][f]

## More than ten arguments that begin with @ make a program fail at startup

- Line 341, medium, ran on Windows.
- Problem: The variable `nesting` should limit how deep @files can include each other. But it counts every argument that begins with @, whether or not such a file exists, and never goes down. The 11th one calls api_fatal().
- Example: From cmd.exe or another Windows program: `p @1 @2 @3 @4 @5 @6 @7 @8 @9 @10 @11`. It ends with "fatal error - Too many levels of nesting for @11" before main(); expected eleven arguments.
- Fix: Count only files that were really inserted, and lower the count when the scan has passed the end of an inserted file, e.g. by remembering strlen (cmd) before each insertion.
- Run: `./run dcrt0/atargs.c`
- Printed:

		BUG: command line: p @1 @2 @3 @4 @5 @6 @7 @8 @9 @10 @11 -> exit code 0x100,       0 [main] atargs 256 C:\b\dcrt0\test\atargs.exe: *** fatal error - Too many levels of nesting for @11

## UNC paths lose backslashes if the server name doesn't begin with a letter

- Line 203, medium, ran on Windows.
- Problem: is_dos_path() only accepts `\\server\` if the third character is a letter. For `\\192.168.1.5\share` or `\\?\C:\`, globify() therefore treats backslashes as escapes, so the leading `\\` becomes one backslash, and without quotes all single ones vanish.
- Example: A Windows program passes `"\\192.168.1.5\share\my file"`. The program gets `\192.168.1.5\share\my file`; expected `\\192.168.1.5\share\my file`. `"\\server\share\my file"` works.
- Fix: In is_dos_path(), replace isalpha ((s)[2]) with a test that the third character exists and is no backslash.
- Run: `./run dcrt0/unc.c`
- Printed:

		BUG: command line: p "\\192.168.1.5\share\my file" -> [p][\192.168.1.5\share\my file], expected [p][\\192.168.1.5\share\my file]

## A relative Windows path with parentheses loses its backslashes

- Line 209, medium, ran on Windows.
- Problem: The test whether an argument needs globbing also looks for ( and ), although glob() doesn't treat them as special. So the argument goes through glob() for nothing, and because it doesn't begin like a DOS path, glob() removes each backslash as an escape.
- Example: From cmd.exe or Python: `cat.exe Downloads\setup(1).exe`. The program gets `Downloadssetup(1).exe` and can't find it; expected `Downloads\setup(1).exe`. `Downloads\setup.exe` works.
- Fix: Remove ( and ) from the strpbrk() string in globify().
- Run: `./run dcrt0/parens.c`
- Printed:

		BUG: command line: p Downloads\setup(1).exe -> [p][Downloadssetup(1).exe], expected [p][Downloads\setup(1).exe]

## A program in a directory with an apostrophe loses all its arguments

- Line 319, medium, ran on Windows.
- Problem: If a Windows program starts a Cygwin program, build_argv() also treats ' in the program's own path as a quote. It removes the ' and takes everything up to the next ', or the end of the command line, as part of argv[0].
- Example: `C:\O'Brien\p a b` from cmd.exe or Python, which needs no double quotes because the path has no spaces. argv[0] is `/cygdrive/c/OBrien/p a b` and argc is 1; expected argc 3.
- Fix: Only treat ' as a quote if argc > 0, i.e. `*cmd != '"' && (!winshell || !argc || *cmd != '\'')`.
- Run: `./run dcrt0/apostrophe.c`
- Printed:

		BUG: command line: C:\O'Brien\p a b -> [/cygdrive/c/OBrien/p a b], expected [/cygdrive/c/O'Brien/p][a][b]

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

## raise() and kill() of itself hang forever after cygwin_dll_init()

- Line 811, medium, ran on Windows.
- Problem: If the DLL was loaded with LoadLibrary(), dll_crt0_1() calls sigproc_init(), which only queues an APC that is to start the signal thread. Nothing runs the APC until the thread waits alertably, so there is no signal thread, and everything that needs it blocks.
- Example: A Windows program calls LoadLibrary ("cygwin1.dll"), cygwin_dll_init(), signal (SIGUSR1, handler) and raise (SIGUSR1). raise() never returns; expected the handler to run.
- Fix: Take upstream's commit 423660251588 ("Cygwin: cygthread: Start detached threads at once if loaded dynamically"). The handler only runs in the main thread if the bug of `_cygtls::call2()` is fixed, too.
- Run: `CC_ARGS="-nostdlib -Wl,-e,start -lkernel32 -luser32 -lgcc" ./run dcrt0/dynsig.c`
- Printed:

		BUG: raise (SIGUSR1) didn't return within 5 s, expected the handler to run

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
