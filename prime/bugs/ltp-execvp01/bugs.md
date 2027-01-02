# Bugs found in winsup/testsuite/winsup.api/ltp/execvp01.c

[README.md](../README.md) explains this.

## execvp01 passes even if execvp() fails and never executes anything

- Line 185, high, ran on Windows. The list has it at winsup/testsuite/winsup.api/ltp/execve01.c:186, because [that file](../ltp-execve01/bugs.md) has the same bug.
- Problem: The child ends with exit(errno) if execvp() returns, but the parent only checks WIFEXITED(status), which is true then, too, and prints PASS without looking at the exit status. So no error from execvp() can make the test fail; only a child that is killed by a signal can. In "make check", the test never executes a program at all: testsuite/Makefile.am only puts sh, sleep and ls into testinst/bin, so /usr/bin/test doesn't exist there, and execvp() always fails with ENOENT.
- Example: Run the unchanged execvp01 in a Cygwin without /usr/bin/test.exe, or with an execvp() that only returns -1 with ENOSYS. Actual: "PASS : execvp - properly exec's a simple program.." and exit status 0. Expected: FAIL and exit status 1.
- Fix: Execute a program that testinst/bin has and that exits with 0, e.g. execvp("/usr/bin/sleep", args) with the arguments "sleep", "0", and only pass if WIFEXITED(status) && WEXITSTATUS(status) == 0. Tried: it passes with the real execvp(), and fails with ENOSYS and with ENOENT.
- Also in: ltp/execv01.c, ltp/execve01.c, ltp/execlp01.c, ltp/execl01.c, ltp/execle01.c
- Run: `./run ltp-execvp01/never-fails.c`
- Printed:

		BUG exit status of execvp01: 0 with the real execvp() (expected: 0), 0 if execvp() always fails with ENOSYS (expected: 1), 0 if the program is missing (expected: 1)

## What else was checked

I read the whole test, the parts of libltp that it uses, execvp() in exec.cc, and how "make check" and ./test-dll run it; upstream's file is identical. The only real bug is the missing check of the child's exit status: ltp-execvp01/make-check.sh runs the unchanged test in a minimal Cygwin like that of "make check", where strace shows the child ending with status 2 (ENOENT) while the test passes. With /usr/bin/test.exe missing, the five sibling tests pass in the same way, and execl01 and execle01 never execute anything anywhere, because they use the relative path "test" in an empty directory. The unchecked result of waitpid(), the signal handlers, the message formatting and the exit status after TFAIL looked suspicious but cause no separate bug, and nothing is left open.
