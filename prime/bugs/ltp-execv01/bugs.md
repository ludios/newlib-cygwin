# Bugs found in winsup/testsuite/winsup.api/ltp/execv01.c

[README.md](../README.md) explains this.

## execv01 passes even if execv() fails, and "make check" never executes anything

- Line 182, high, ran on Windows. The list has it at winsup/testsuite/winsup.api/ltp/execve01.c:186, because [that file](../ltp-execve01/bugs.md) has the same bug.
- Problem: After a failed execv(), the child calls exit(errno), and the parent prints PASS for any child that exited normally, whatever its exit status is. The result of waitpid() isn't checked either, so only a child killed by a signal, or a failed fork(), makes the test fail. In the minimal Cygwin that "make check" sets up (only sh, sleep and ls), /usr/bin/test doesn't even exist, so there execv() always fails with ENOENT and the test still passes.
- Example: Run execv01 with an execv() that only sets errno to ENOSYS and returns -1, or in a Cygwin without /usr/bin/test.exe, as in "make check". Actual: "PASS : execv - properly exec's a simple program.." and exit status 0. Expected: FAIL and an exit status other than 0.
- Fix: Execute /usr/bin/sh, which "make check" provides, with the arguments "sh", "-c", "exit 200", and only pass if waitpid() returns pid and the child exited with status 200, which is no errno. /usr/bin/test without arguments exits with 1, the same as EPERM, so checking its status wouldn't be enough.
- Also in: ltp/execl01.c, ltp/execle01.c, ltp/execlp01.c, ltp/execve01.c, ltp/execvp01.c
- Run: `./run ltp-execv01/never-fails.c`
- Printed:

		BUG exit status of execv01: 0 with the real execv() (expected: 0), 0 if execv() always fails (expected: not 0), 0 if the program is missing (expected: not 0)

## What else was checked

I read the whole test, the parts of libltp that it uses, and how "make check" and ./test-dll run it, and ran it unchanged, with a broken execv(), and in a minimal Cygwin like that of "make check" (make-check.sh in the work directory). The proposed fix passes with a working execv() in both environments and fails with the broken ones (work directory, fixed/). The options -i, -I, -P, -e, -f, -t and -h work; I didn't try -p. With -c 3, the test exits with status 4, because the copies share one temporary directory and each deletes it; I don't report that, as the cause is in libltp and nothing uses that option. The five other files were only compared by reading: they have the same check, and execl01 and execle01 execute the relative path "test" in an empty directory, so their exec should always fail.
