# Bugs found in winsup/testsuite/winsup.api/ltp/getpgid01.c

[README.md](../README.md) explains this.

## The test getpgid01 always exits with 0, even if getpgid() fails, lies or crashes

- Line 97, high, ran on Windows.
- Problem: All checks run in a forked child, and the parent is the process that the testsuite started. The parent only prints "getpgid01 FAILED" as TINFO if the child's status isn't 0, and then calls exit(0) in any case, so the testsuite always counts the test as passed. In addition, TST_TOTAL is 1 although the child reports 4 results, so after the first result tst_brkm() drops the TBROK of the handler for unexpected signals: if getpgid() crashes in block 2, 3 or 4, even the child exits with 0, and the parent prints "getpgid01 PASSED".
- Example: Run getpgid01 with a getpgid() that always returns -1 with EPERM, returns a wrong ID, or raises SIGSEGV. Actual: exit status 0 each time. Expected: a status other than 0, so that `make check` and ./test-dll report a failure.
- Fix: In the parent, report TPASS if ex_stat is 0 and TFAIL otherwise, and call tst_exit() instead of exit(0); also set TST_TOTAL to 4. Tried on a copy of the test: it then fails with all three broken versions and still passes with the real getpgid(), while without the change of TST_TOTAL it still misses the crash.
- Also in: ltp/getppid02.c, ltp/pipe10.c, ltp/alarm07.c, ltp/alarm03.c
- Run: `./run ltp-getpgid01/never-fails.c`
- Printed:

		BUG: getpgid01 exited with 0 (passed) for 3 of 3 broken getpgid()s, expected 0 of 3 (the program includes the repository's getpgid01.c and libltp unchanged, and only replaces the test's calls of getpgid() by a broken function)

## What else was checked

I read the whole test, the parts of libltp that it uses, cygrun.sh, and getpgid() in syscalls.cc, and compared the test with six versions of LTP: those of 2012 to 2019 also ignore the result, the one of 2023 reports TPASS or TFAIL but still calls exit(0), and the current one is rewritten. The other files in same_bug_in I only read: in getppid02, pipe10 and alarm07 the only check is in a child whose status is ignored, and in alarm03 this is true for the child's half. Not bugs: block 5 (getpgid(1)) is left out on Cygwin on purpose, as it has no process 1, and the message `\"getpgid(1)\"` in block 4 is only a wrong label. Block 4 would fail if the leader of the process group had already ended, e.g. in `true | ./getpgid01` in an interactive shell, but from reading the code that shouldn't happen in the testsuite, where the test should be the leader itself; I didn't run that.
