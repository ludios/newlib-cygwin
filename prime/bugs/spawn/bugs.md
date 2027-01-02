# Bugs found in winsup/cygwin/spawn.cc

[README.md](../README.md) explains this.

## popen(), system(), `spawn*()` and a failed exec() drop the impersonation after seteuid()

- Line 719, high, ran on Windows.
- Problem: worker() calls deimpersonate() before CreateProcess(), but only calls reimpersonate() if CreateProcess() fails and the mode isn't `_P_OVERLAY`. So after every successful popen(), system() or `spawn*()`, and after an exec() that fails in CreateProcess(), the calling thread runs with the original, privileged token again, although geteuid() still returns the other user. Commit 6a375e032538 (2013) moved the call into the error branch by mistake; before, it was done for `mode != _P_OVERLAY || !rc`.
- Example: An elevated process switches to a restricted token (or a service switches to another user) with seteuid(), then calls pclose (popen ("true", "r")). After that, open ("/cygdrive/c/Windows/System32/drivers/etc/hosts", O_WRONLY) works; expected: EACCES, as directly after seteuid().
- Fix: Call `::cygheap->user.reimpersonate ()` after CreateProcess() if `mode != _P_OVERLAY || !rc`, as before 2013. A DLL with this change passed the test.
- Run: `ADMIN=1 CC_ARGS=-ladvapi32 ./run spawn/imp.c`
- Printed:

		BUG after popen(): impersonated 0 (expected 1), may write a file of the administrators: 1 (expected 0)

## Starting processes in two threads at once mixes up the pipes that waitpid() relies on

- Line 549, high, ran on Windows.
- Problem: worker() creates the inheritable pipe of the new child (prefork()) and temporarily makes my_wr_proc_pipe not inheritable, without any lock until CreateProcess(). If another thread starts a process in between, that one inherits the first child's pipe, so waitpid() for the first child waits until the unrelated process ends, too. Or, if the other thread calls exec(), the new program doesn't get my_wr_proc_pipe, so waitpid() in the parent returns at once with status 0 although the program still runs (execlost.c).
- Example: Two threads at the same moment: system ("sleep 10") and system ("true"). In about 5 % of the cases, system ("true") takes 10 s; expected: some milliseconds.
- Fix: Hold one lock in worker() from before set() until after postfork(), or until CreateProcess() for an exec. A DLL with such a lock passed race.c three times and 60 rounds of execlost.c. fork() should take the same lock.
- Run: `T=90 ./run spawn/race.c; T=250 ./run spawn/execlost.c`
- Printed:

		BUG 2 of 19 calls of system ("true") took more than 5 s, the longest 10.1 s (expected: none). With execlost.c: BUG waitpid() returned after 0.3 s with status 0, but the program runs for 1.5 s and returns 7 (round 2)

## exec() overflows a cygheap block if another thread starts a child; the new program crashes

- Line 341, medium, ran on Windows.
- Problem: cygheap_exec_info::alloc() makes room for as many children as there are at that moment, without a lock. Later, record_children() (sigproc.cc), now with the lock, writes as many entries as there are then. If another thread has added a child in between, they overwrite the header of the next cygheap block, and the new program crashes in the cygwin1.dll startup code with 0xC0000142, which the parent sees as status 127.
- Example: One thread calls system ("true") in a loop, the main thread calls execl(). In 5 of 40 cases the new program dies with status 127 before main(); with fork() in the other thread, in 38 of 40 (execforkcrash.c). Expected: it runs, as on Linux.
- Fix: In child_info_spawn::record_children() (sigproc.cc), which runs with the lock held, enlarge moreinfo with crealloc_abort() to the current number of children before filling it. A DLL with this change had no crash in 75 rounds.
- Run: `T=120 ./run spawn/execcrash.c`
- Printed:

		BUG 5 of 40 programs started by execl() while another thread called system() died while starting, with status 127 (expected: none)

## exec() hangs for 80 s if another thread calls system(), `spawn*()` or fork() at that moment

- Line 600, medium, ran on Windows.
- Problem: For an exec, set() takes sync_proc_subproc, and then worker() waits for cygheap->lock(). A thread that starts a child holds cygheap->lock() and waits for sync_proc_subproc in child.remember(). Both wait until the 40 s timeout of get_proc_lock() has passed twice, and that child isn't recorded properly.
- Example: 4 threads call system ("true") in a loop, the main thread calls execl(). In about 1 of 25 cases, the new program only starts after 80 s, with messages such as "get_proc_lock: Couldn't acquire sync_proc_subproc". Expected: it starts at once.
- Fix: Take both locks in the same order everywhere. A lock in worker() that is taken before set() and held until after postfork() fixed it for system(); fork() has to take it, too (execforkhang.c shows the hang with fork()).
- Also in: fork.cc
- Run: `T=200 ./run spawn/exechang.c`
- Printed:

		BUG execl() while 4 threads call system(): has hung for 15 s (expected: runs at once)

## spawnlp() and spawnlpe() run a program in the current directory although it isn't in PATH

- Line 1034, medium, ran on Windows.
- Problem: spawnlp() and spawnlpe() call find_exec() without FE_NNF. If the program isn't in PATH, find_exec() then returns the absolute path of that name in the current directory, and spawnve() runs it. spawnvp(), spawnvpe() and execlp() use FE_NNF and fail with ENOENT; commit b61dc22adaf8 forgot these two.
- Example: PATH=/usr/bin:/bin, and the current directory contains an executable "myprog". spawnlp (`_P_WAIT`, "myprog", "myprog", NULL) runs it; expected: -1 with ENOENT, as from spawnvp(). In a directory that others can write to, this is a security hole.
- Fix: Use `find_exec (file, buf, "PATH", FE_NNF) ?: ""` in both functions, as spawnvp() does. A DLL with this change passed the test.
- Run: `./run spawn/cwdexec.c`
- Printed:

		BUG spawnlp: 0, No error (expected -1, ENOENT)

## system() gives up when a signal handler runs, while the command goes on

- Line 888, medium, ran on Windows.
- Problem: worker() calls waitpid() only once for `_P_SYSTEM`. If a handler that was installed without SA_RESTART runs meanwhile, waitpid() fails with EINTR, and system() returns 0x7f at once. The command still runs, nobody reaps it, and its real status is lost.
- Example: sigaction (SIGALRM) with a handler and sa_flags = 0, alarm (1), then system ("sleep 3; exit 5"). It returns 0x7f after 1 s; expected: 0x500 after 3 s, as on Linux.
- Fix: For `_P_SYSTEM`, repeat waitpid() while it fails with EINTR, as in the example in POSIX.
- Run: `./run spawn/sysintr.c`
- Printed:

		BUG system(), while SIGALRM arrives: 0x7f, Interrupted system call, the command still runs (expected: 0x500)

## system() loses sa_flags and sa_mask of the program's SIGINT and SIGQUIT handlers

- Line 267, medium, ran on Windows.
- Problem: system_call_handle sets and restores the handlers of SIGINT and SIGQUIT with signal(), which only keeps the function. Afterwards SA_SIGINFO is gone, SA_RESTART is set, and sa_mask contains only the signal itself.
- Example: Install a SIGINT handler with sigaction() and sa_flags = 0, call system ("true"), then wait in read(). Ctrl+C no longer interrupts read(); expected: EINTR, as on Linux.
- Fix: Save and restore both with sigaction() and a struct sigaction instead of signal().
- Run: `./run spawn/sysflags.c`
- Printed:

		BUG system() changed SIGINT: sa_flags from 0x2 to 0x10000000, SIGUSR1 in sa_mask from 1 to 0 (expected: no change)

## Two overlapping system() calls in different threads leave SIGINT and SIGQUIT ignored forever

- Line 246, medium, ran on Windows.
- Problem: Each system() saves the current handler and sets SIG_IGN. The second call saves the SIG_IGN of the first one and restores that at the end. If it ends last, the program ignores Ctrl+C from then on. The second command also inherits SIG_IGN.
- Example: Thread 1 calls system ("sleep 1"), and half a second later thread 2 calls system ("sleep 2"). Afterwards the handler of SIGINT is SIG_IGN; expected: the program's handler, as with glibc, which counts the calls.
- Fix: As glibc does: count the running system() calls under a lock. Only the first saves the handlers and sets SIG_IGN, and only the last one restores them.
- Run: `./run spawn/systhreads.c`
- Printed:

		BUG after two overlapping calls of system(), SIGINT is ignored (expected: handled)

## execvp() and posix_spawnp() overflow a 32 KB buffer if the program name is longer

- Line 150, medium, ran on Windows.
- Problem: find_exec() copies the name behind each directory of PATH with stpcpy() into a buffer of NT_MAX_PATH (32768) bytes, without checking the length. A longer name without a slash overwrites the heap behind it.
- Example: execvp() with a name of 33000 characters kills the process without a message, and one with a million characters ends with SIGSEGV. `env "$name"` and `nohup "$name"` silently do nothing if it has 32800 characters. Expected: -1 with ENAMETOOLONG.
- Fix: In the loop, skip a directory if its length plus strlen (name) + 2 exceeds NT_MAX_PATH. If nothing is found because of that, set ENAMETOOLONG.
- Run: `./run spawn/longname.c`
- Printed:

		BUG execvp() of a name with 1000000 characters: process killed by "Segmentation fault" (expected: File name too long)

## exec functions ignore errors of the path: execvp() crashes for a symlink loop, "/bin/sh/" runs

- Line 55, medium, ran on Windows.
- Problem: perhaps_suffix() never looks at buf.error, only at isdir() and exists(). After ELOOP, exists() is true but the Windows path is NULL, so strchr() faults: execvp() crashes, as find_exec() has no `__try`, and execv() fails with EFAULT. ENOTDIR and ENAMETOOLONG become ENOENT, and a file with a trailing slash is run.
- Example: symlink ("selfloop", "/tmp/selfloop"); execvp ("/tmp/selfloop", argv) ends with SIGSEGV; expected: ELOOP. execv ("/bin/sh/", argv) runs the shell; expected: ENOTDIR, which stat() reports, too.
- Fix: After buf.check() in perhaps_suffix(), return NULL with err = buf.error if that is set.
- Run: `./run spawn/execerr.c`
- Printed:

		BUG execvp() of a symlink to itself: killed by "Segmentation fault" (expected: Too many levels of symbolic links)

## exec() of a script that is its own interpreter runs for 18 s and then crashes

- Line 1105, medium, ran on Windows.
- Problem: The loop in av::setup() that resolves "#!" lines has no limit. If a script names itself as its interpreter, or two scripts name each other, it goes on adding arguments and calling alloca() until the stack overflows.
- Example: /tmp/selfscript contains "#!/tmp/selfscript". execv() of it uses CPU time for about 18 s, then the process dies with SIGSEGV. Expected: -1 with ELOOP at once.
- Fix: Count the rounds of the loop and fail with ELOOP after a few. Linux allows about 5.
- Run: `T=60 ./run spawn/selfscript.c`
- Printed:

		BUG execv() of a script that is its own interpreter: killed by "Segmentation fault" (expected: Too many levels of symbolic links)

## spawnl() with more than 255 arguments and execl() with more than 1023 overflow the stack

- Line 979, medium, ran on Windows.
- Problem: spawnl(), spawnle(), spawnlp() and spawnlpe() copy their arguments into `argv[256]` without checking the number. execl(), execle() and execlp() in exec.cc do the same with `argv[1024]`. More arguments overwrite the return address.
- Example: spawnl (`_P_WAIT`, "/bin/true", "true", ...) with 300 arguments ends with SIGSEGV; expected: it runs. execl() of a missing program with 1100 arguments ends with SIGSEGV; expected: ENOENT (execl.c).
- Fix: Count the arguments in a first pass with va_arg(), then allocate argv with that size, as glibc does.
- Also in: exec.cc
- Run: `./run spawn/many.c; ./run spawn/execl.c`
- Printed:

		BUG spawnl() with 300 arguments: killed by Segmentation fault

## An argument of a batch file is run as a command if it contains &, | or >

- Line 380, medium, ran on Windows.
- Problem: worker() lets linebuf::fromargv() (winf.cc) build the command line for .bat and .cmd files, too. That only quotes arguments with blanks, tabs, newlines or double quotes. But Windows passes the line to cmd.exe, which also interprets & | < > ^, so part of an argument gets run or becomes a redirection.
- Example: /tmp/show.bat "a&echo>created" creates the file "created", and the batch file only gets "a". Expected: the batch file gets the whole argument. With arguments from others, such as file names, this is a security hole (known as BatBadBut).
- Fix: If the program is a .bat or .cmd file, put every argument with a special character of cmd.exe into double quotes, and write an embedded double quote as two. That is in linebuf::fromargv() in winf.cc.
- Run: `./run spawn/bat.c`
- Printed:

		BUG the argument "a&echo>created" of a batch file was run as a command: file created, and the batch file got {a} (expected: not created, {"a&echo>created"})

## A failed posix_spawn() leaves a zombie that the program doesn't know of

- Line 1355, medium, ran on Windows.
- Problem: After an error, the child signals the semaphore and only then calls `_exit()`. `__posix_spawn_sem_wait_and_close()` returns at once, and do_posix_spawn() (newlib/libc/posix/posix_spawn.c) calls waitpid() with WNOHANG, before the child has ended. So each failure leaves a zombie, and a later wait() returns an unknown pid.
- Example: posix_spawn() of "/nonexistent" 10 times, then waitpid (-1, NULL, WNOHANG) in a loop finds 10 children; expected: none (ECHILD), as on Linux.
- Fix: In do_posix_spawn() in newlib/libc/posix/posix_spawn.c, call waitpid (p, NULL, 0) after an error, and repeat it on EINTR. The child ends at once in this case.
- Run: `./run spawn/zombie.c`
- Printed:

		BUG 10 failed calls of posix_spawn() (No such file or directory) left 10 children (expected 0)

## execvp() fails with ENOENT instead of EACCES for a file that may not be run

- Line 158, medium, ran on Windows.
- Problem: If find_exec() finds a file in PATH without execute permission, it goes on searching, but doesn't remember that. For a directory, it does set EACCES, but then the callers turn the NULL into "", and worker() sets ENOENT for that.
- Example: PATH contains a file "noexec" with mode 0644: execvp ("noexec", argv) fails with ENOENT. execvp ("/tmp/acc/adir", argv) of a directory does, too. Expected: EACCES in both cases, as on Linux, so that e.g. env returns 126 and not 127.
- Fix: In find_exec(), remember EACCES in `err` when a candidate is skipped for its permission or is a directory. Let the callers return -1 if it returns NULL, instead of passing "".
- Also in: exec.cc
- Run: `./run spawn/execacces.c`
- Printed:

		BUG execvp() of a file in PATH without x permission: No such file or directory (expected: Permission denied)

## A Windows program can't get more than about 10900 CJK characters: E2BIG

- Line 380, low, ran on Windows.
- Problem: linebuf::fromargv() (winf.cc) compares the number of bytes of the command line with 32767, but Windows counts UTF-16 units. In UTF-8, a CJK character has three bytes, so the limit is three times too low for it.
- Example: spawnv() of whoami.exe with one argument of 12000 Japanese characters fails with E2BIG. Expected: it runs, as with 30000 ASCII characters.
- Fix: In linebuf::fromargv() in winf.cc, if ix >= MAXWINCMDLEN, compare the result of sys_mbstowcs (NULL, 0, buf) with the limit before failing.
- Run: `./run spawn/e2big.c`
- Printed:

		BUG a Windows program with an argument of 12000 Japanese characters (36000 bytes): -1, Argument list too long (expected to run)

## If system() can't start the shell, it runs the program's own pthread cleanup handler

- Line 260, low, ran on Windows.
- Problem: The destructor of system_call_handle always calls `_pthread_cleanup_pop` (1) for system(), but only arm() pushes a handler, and that runs after the shell has started. If worker() fails before, the destructor removes and runs the innermost handler of the program, e.g. one that unlocks a mutex or frees memory.
- Example: pthread_cleanup_push (f, NULL), then system ("true") while no more processes are allowed (setrlimit (RLIMIT_NPROC)). f() gets called, although the thread goes on; expected: it isn't called.
- Fix: Remember in arm() that the handler was pushed, and only pop it then. Otherwise, only send `__SIGNOHOLD` in the destructor.
- Run: `./run spawn/syscleanup.c`
- Printed:

		BUG system() failed (0x7f, Resource temporarily unavailable) and ran the program's cleanup handler 1 times (expected: 0)

## execve() with an empty argv[] fails with E2BIG

- Line 1094, low, ran on Windows.
- Problem: av::setup() takes argc == 0 as the sign that no memory could be allocated, and sets E2BIG. But argc is also 0 if the program passes an empty array.
- Example: char `*none[]` = { NULL }; execve (path, none, environ) fails with E2BIG. Expected: the program runs. Linux gives it argv[0] = "" since 5.18.
- Fix: Check whether argv is NULL instead of argc, and if ac_in is 0, use one empty string as argv[0], as Linux does.
- Run: `./run spawn/argc0.c`
- Printed:

		BUG execve() with an empty argv[]: Argument list too long (expected to run the program)

## execvp() fails with ENOEXEC for a script whose first line is "#! " and nothing else

- Line 1210, low, ran on Windows.
- Problem: The loop that removes blanks at the end of the "#!" line doesn't check len. If only blanks follow "#!", it goes on before the start, len becomes huge, and memcpy() gets nearly SIZE_MAX bytes. It faults at once, and the `__except` of the block above treats the script as a Windows program and closes the handle of the mapping a second time.
- Example: A script with "#! " in the first line and "exit 42" in the second: execvp() fails with ENOEXEC. Expected: /bin/sh runs it, as on Linux, and as it does here without the blank.
- Fix: Write `while (len && (ptr[len - 1] == ' ' || ptr[len - 1] == '\t'))`.
- Run: `./run spawn/blank.c`
- Printed:

		BUG execvp() of a script that begins with "#! ": Exec format error (expected: is run)

## spawn with a full table of children leaves a suspended process behind forever

- Line 815, low, ran on Windows.
- Problem: If child.remember() fails because the process already has 5119 children, worker() closes the handles of the new process and returns -1 with EAGAIN. The process was created suspended, so it stays until somebody kills it. The FIXME only says that the child is in a "strange state".
- Example: Call spawnv (`_P_NOWAIT`, "/bin/true", argv) without waiting until it fails. Each failed call leaves one suspended true.exe. Expected: no process.
- Fix: Call TerminateProcess (pi.hProcess, 1) before closing the handles, as fork() does in its cleanup code. The branch for `!child` above needs the same.
- Run: `T=500 ./run spawn/full.c`
- Printed:

		BUG 3 programs still exist after all children were reaped (expected 0)

## system(), popen() and `spawn*()` ignore SCHED_RESET_ON_FORK

- Line 811, low, ran on Windows.
- Problem: worker() copies nice and sched_policy to the child and uses the priority class of the parent, even if sched_reset_on_fork is set. It also clears that flag in the child, so the command and all its children keep the realtime policy. fork() does it right.
- Example: sched_setscheduler (0, SCHED_FIFO | SCHED_RESET_ON_FORK, &sp), then system(): the command runs with SCHED_FIFO. Expected: SCHED_OTHER, as after fork(), and as on Linux, where system() uses a fork.
- Fix: For modes other than `_P_OVERLAY`, use the code at the start of frok::parent() in fork.cc that computes nice value, policy and priority class, e.g. as a shared function.
- Run: `./run spawn/sched.c`
- Printed:

		BUG policy of the child after fork() 3, system() 1, popen() 1 (expected SCHED_OTHER, 3)

## After execve() failed with EFAULT, each signal from another process takes 100 ms

- Line 904, low, ran on Windows.
- Problem: For an exec, worker() sets myself->sendsig to NULL, but only restores it if CreateProcess() fails. If an invalid envp causes a fault in build_env(), it stays NULL. From then on, kill() in other processes looks for it for 100 ms before it uses exec_sendsig.
- Example: execve ("/bin/true", argv, (char **) 8) fails with EFAULT, and the process goes on. Then kill() from a child takes 110 ms per signal; expected: less than 1 ms, as before.
- Fix: Restore sendsig and clear exec_sendsig in one place at the end of worker(), if reset_sendsig is set, for all errors. reset_sendsig must be volatile because of `__try`.
- Run: `./run spawn/kill.c`
- Printed:

		BUG kill() from a child takes 0.0 ms before and 110.6 ms after the failed execve()

## What else was checked

I read all of spawn.cc and what it calls in winf.cc, sigproc.cc, pinfo.cc, fork.cc, environ.cc and posix_spawn.c. Every bug listed was shown with the unchanged DLL, and changed DLLs confirmed the causes and fixes of the first five. These suspicions were wrong: a failed system() doesn't block signals for good (any new signal ends the hold), execve() with an invalid path gives EFAULT, the huge memcpy() for "#! " damages nothing, and the fork's attach_mutex_guard keeps the same lock order as fork(). I couldn't settle two things: whether fork() in one thread can also inherit the pipe of a spawn in another (120 rounds didn't show it), and whether the compiler ever reuses the stack of wstname, which si.lpDesktop still points to after its block has ended.
