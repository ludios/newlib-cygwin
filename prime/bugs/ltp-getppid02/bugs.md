# Bugs found in winsup/testsuite/winsup.api/ltp/getppid02.c

[README.md](../README.md) explains this.

## getppid02 always passes, because the parent ignores the result of its child

- Line 107, high, ran on Windows. The list has it at winsup/testsuite/winsup.api/ltp/getpgid01.c:97, because [that file](../ltp-getpgid01/bugs.md) has the same bug.
- Problem: Only the child calls getppid() and checks the result, so a TFAIL only changes the exit status of the child. The parent calls wait(NULL) and then exit(0), whatever the child's status was, even if it crashed. "make check" and ./test-dll only look at the exit status of the parent, so the test passes however broken getppid() is (only a failing fork() is noticed).
- Example: Run the unchanged test with a getppid() that returns a wrong pid, or -1: it prints "getppid01 1 FAIL : getppid() failed", but exits with 0. Expected is a status other than 0.
- Fix: In the parent, call waitpid(pid, &status, 0), report TBROK if that fails or if !WIFEXITED(status), and otherwise call exit(WEXITSTATUS(status)) instead of exit(0). With this change, the same program prints "ok": status 0 with a right getppid(), 1 with both broken ones.
- Also in: ltp/alarm07.c, ltp/getpgid01.c, ltp/pipe10.c, ltp/alarm03.c
- Run: `./run ltp-getppid02/ignored_child.c`
- Printed:

		BUG exit status of getppid02: 0 with a right getppid() (expected 0), 0 if it returns a wrong pid, 0 if it returns -1 (expected: not 0)

## What else was checked

I read the whole test, libltp's result and signal functions, and both runners (cygrun.sh with automake, and ./test-dll), which only look at the exit status; the one real bug is that the test can't fail. getpid02 also compares getppid() with the parent's pid and does check its child's status, so a broken getppid() would still be noticed there. Of the files with the same bug, I ran alarm07 (ltp-getppid02/alarm07_too.c: it prints FAIL and exits with 0); getpgid01, pipe10 (whose parent doesn't even wait) and alarm03 (only the child's half of its checks) I only read. The unusual loop, in which the child goes on as the next parent with -i, is harmless, and the wrong name `\"getppid01\"` in the output is only cosmetic.
