# Bugs found in winsup/testsuite/winsup.api/ltp/execlp01.c

[README.md](../README.md) explains this.

## execlp01 reports PASS even if execlp() fails

- Line 184, high, ran on Windows. The list has it at winsup/testsuite/winsup.api/ltp/execve01.c:186, because [that file](../ltp-execve01/bugs.md) has the same bug.
- Problem: If execlp() fails, the child calls exit(errno), and the parent reports TPASS for every child that exited, whatever its exit status is. So a failed execlp() counts as a success; only a child killed by a signal gives TFAIL. In the minimal Cygwin that `make check` uses, execlp() always fails with ENOENT, because testinst/bin only gets sh, sleep and ls, but the test executes /usr/bin/test.
- Example: Run execlp01 in a Cygwin without /usr/bin/test, such as the testinst directory of `make check`. Actual: "execlp01 1 PASS : execlp - properly exec's a simple program.." and exit status 0. Expected: FAIL and exit status 1, because execlp() returned -1 with ENOENT.
- Fix: Execute something that is there and has a status of its own, e.g. execlp ("sh", "sh", "-c", "exit 42", NULL), and only report TPASS if WIFEXITED (status) && WEXITSTATUS (status) == 42. The name without a slash also makes it test the search in PATH, which "/usr/bin/test" skips; Tried fix, and it passes with sh and fails without it.
- Also in: ltp/execl01.c, ltp/execle01.c, ltp/execv01.c, ltp/execve01.c, ltp/execvp01.c
- Run: `./run ltp-execlp01/noexec.c`
- Printed:

		BUG: execlp() failed with ENOENT, and the exit status of execlp01.c is 0 (expected: 1, TFAIL)

## What else was checked

I read all of execlp01.c, the libltp functions and macros that it uses, and how `make check` and ./test-dll run it. The only real bug is that it passes although execlp() fails; noexec.c shows this for the unchanged execlp01.c and, with -DSOURCE, for its five siblings, and execlp01 also passes in a directory laid out like testinst, without /usr/bin/test. In the full Cygwin of ./test-dll, /usr/bin/test exists, so execlp() does work there, but the test would pass there without it, too. These suspicions turned out to be harmless: the unchecked waitpid(), the missing include of stdlib.h (test.h has it), NULL as the last variadic argument, and TEST_ERROR_LOG in the failure branch; nothing is left unsettled.
