# Bugs found in winsup/testsuite/winsup.api/ltp/execl01.c

[README.md](../README.md) explains this.

## execl01 never executes a program and passes even if execl() always fails

- Line 186, high, ran on Windows. The list has it at winsup/testsuite/winsup.api/ltp/execve01.c:186, because [that file](../ltp-execve01/bugs.md) has the same bug.
- Problem: The child calls execl("test", ...) in a new, empty temporary directory, and execl() doesn't search PATH, so it always fails with ENOENT, and the child calls exit(errno). The parent only checks WIFEXITED(status), not the exit status, so it takes this failure for success and prints PASS. So the test never runs execl() successfully, and can't notice if execl() is broken.
- Example: Run execl01 with an execl() that always returns -1 with ENOSYS. Actual: "execl01 1 PASS : execl - properly exec's a simple program..", exit status 0. Expected: FAIL and an exit status other than 0. With the real execl(), the call in the test returns with ENOENT, and the test passes, too.
- Fix: Call execl("/bin/sh", "sh", "-c", "exit 200", NULL), and only pass if WIFEXITED(status) && WEXITSTATUS(status) == 200. Tried: it passes with the real execl() and fails with a broken one. /usr/bin/test is no good replacement, because it exits with 1 without arguments, and "make check" only puts sh, sleep and ls into its Cygwin.
- Also in: ltp/execle01.c, ltp/execlp01.c, ltp/execv01.c, ltp/execve01.c, ltp/execvp01.c
- Run: `./run ltp-execl01/never-fails.c`
- Printed:

		BUG exit status of execl01: 0 with the real execl() (expected: 0), 0 if execl() always fails (expected: not 0)

## execl01 -c N fails, because its copies remove each other's temporary directory

- Line 221, low, ran on Windows.
- Problem: setup() calls tst_tmpdir() before TEST_PAUSE, and TEST_PAUSE is what forks the copies for the option -c (or the variable USC_COPIES). So all copies share one directory, and each of them removes it at the end. All but one then warn that it is gone, and exit with status 4, although execl() did nothing wrong.
- Example: execl01 -c 3. Actual: "WARN : tst_rmdir(): rmobj(/tmp/exeffffcc45.0) failed: ... No such file or directory", and exit status 4 in 9 of 10 runs. Expected: exit status 0. "make check" and ./test-dll don't use this option.
- Fix: Call tst_tmpdir() after TEST_PAUSE in setup(), as LTP itself has done since 2012 at the latest; with that, 0 of 10 runs failed. If the first bug is fixed with /bin/sh, the test needs no temporary directory at all, so tst_tmpdir() and tst_rmdir() can go instead.
- Also in: ltp/execle01.c, ltp/execlp01.c, ltp/execv01.c, ltp/execve01.c, ltp/execvp01.c
- Run: `./run ltp-execl01/copies.c`
- Printed:

		BUG: 9 of 10 runs of execl01 -c 3 failed (expected: 0)

## What else was checked

I read the whole test and the parts of libltp that it uses, compared it with its five siblings and with LTP's versions of 2012, 2014 and today, and ran it unchanged on Windows with a real and a broken execl(). The five siblings also pass with broken exec functions, which I ran; for the bug with -c, I only compared their code, and a script found the same order of calls in 64 more LTP tests, which I didn't look at one by one. One suspicion was wrong: a child that crashes before the exec is noticed, but only by accident, because its signal handler removes the temporary directory and the parent then warns. Nothing is left open.
