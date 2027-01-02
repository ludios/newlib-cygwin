# Bugs found in winsup/testsuite/winsup.api/ltp/pipe10.c

[README.md](../README.md) explains this.

## pipe10 passes whatever its child reads, because the parent never waits for it

- Line 131, high, ran on Windows. The list has it at winsup/testsuite/winsup.api/ltp/getpgid01.c:97, because [that file](../ltp-getpgid01/bugs.md) has the same bug.
- Problem: The child does the actual test: it reads from the pipe and compares the data. But the parent calls exit(0) right after fork(), without wait(), and cygrun and test-dll only look at the exit status of that parent. So no failure in the child, be it wrong data, an error, a hang or a crash, can make the test fail.
- Example: Run the unchanged pipe10.c with a read() that returns wrong data, fails with EIO, or hangs in the child. Actual: the child prints FAIL or BROK (or nothing, if it hangs), and pipe10 exits with status 0. Expected: a status other than 0, or a timeout. The same happens with -i 3.
- Fix: Let the child call cleanup() after its check, so that it exits with its result, and replace the parent's exit(0) with wait(&status) and a TFAIL if the status isn't 0. Tried, and the test then fails with wrong data and with an error, and hangs with a hanging read(), so that cygrun's time limit ends it.
- Also in: ltp/getpgid01.c, ltp/alarm03.c
- Run: `T=60 ./run ltp-pipe10/parent.c`
- Printed:

		BUG: pipe10 passes if read() returns wrong data, passes if it fails, and passes if it hangs (expected: never passes)

## pipe10 reports PASS if read() or write() transfers only some bytes, or none

- Line 116, medium, ran on Windows.
- Problem: The test should check that the child reads everything that the parent has written. But it accepts each count from 0 on, for write() (line 101) and for read() (line 116), and then compares only as many bytes as were read. With 0 bytes, memcmp() has nothing to compare and returns 0, so lost data counts as correct.
- Example: Run the unchanged pipe10.c with a read() that returns 5 of the 26 bytes, or 0, or with a write() that returns 0. Actual: "PASS : functionality is correct". Expected: a failure, as the 26 bytes didn't arrive. This stays wrong even if the parent waits for the child.
- Fix: Check for "written != length" in line 101 and "red != written" in line 116. A pipe delivers 26 bytes that are already in it at once, so this can't fail for no reason.
- Also in: ltp/pipe01.c
- Run: `./run ltp-pipe10/short.c`
- Printed:

		BUG: pipe10 reports PASS if read() returns 5 of 26 bytes, PASS if it returns 0, PASS if write() returns 0 (expected: never PASS)

## What else was checked

I read pipe10.c, the parts of libltp that it uses, cygrun.c, cygrun.sh and test-dll, and ran the real test on Windows with a broken read() and write(): it can only fail if pipe(), write() or fork() fails in the parent. With both fixes in a copy, it passes when nothing is broken, fails with wrong data, errors and short counts, and hangs when read() hangs; today's LTP also waits for the child and compares the counts. I ran getpgid01 and alarm03 with a broken getpgid() and alarm() as well, and both exit with 0 although their child printed FAIL; for pipe01 I only read the code. The signal setup and the option parsing turned out to be fine, and the descriptors that stay open with -i or -f do no harm, so nothing is left unsettled.
