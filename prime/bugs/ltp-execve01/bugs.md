# Bugs found in winsup/testsuite/winsup.api/ltp/execve01.c

[README.md](../README.md) explains this.

## execve01 passes even if execve() always fails or runs the wrong program

- Line 186, high, ran on Windows.
- Problem: The child calls exit(errno) if execve() returns, and the comment there says that the parent will then fail the test. But the parent only checks WIFEXITED(status), never the exit status, so it reports PASS; only a child that is killed by a signal gives FAIL. Cygwin's "make check" never notices that its test installation only contains sh, sleep and ls, not /usr/bin/test, so execve() always fails with ENOENT there, and the test still passes.
- Example: Remove /usr/bin/test.exe (or let execve() return -1 with ENOSYS) and run execve01. Actual: "execve01 1 PASS : execve - properly exec's a simple program..", exit status 0. Expected: FAIL and an exit status other than 0.
- Fix: Run a program that exits with a status that is no errno, and that "make check" has, e.g. execve("/usr/bin/sh", {"sh", "-c", "exit $EXECVE01", 0}, {"EXECVE01=200", 0}), and only pass if WIFEXITED(status) && WEXITSTATUS(status) == 200. Checking for the status of /usr/bin/test without arguments isn't enough, because that is 1, the same as EPERM; ltp-execve01/fixed.c has this fix, and never-fails.c prints ok for it with -DFIXED in CC_ARGS.
- Also in: ltp/execl01.c, ltp/execle01.c, ltp/execlp01.c, ltp/execv01.c, ltp/execvp01.c
- Run: `./run ltp-execve01/never-fails.c`
- Printed:

		BUG exit status of execve01: 0 with the real execve() (expected: 0), 0 if execve() always fails (expected: not 0), 0 if the program is missing (expected: not 0), 0 if execve() runs /usr/bin/true instead (expected: not 0)

## What else was checked

I read all of execve01.c, the parts of libltp that it uses (test.h, usctest.h, parse_opts.c, tst_res.c, tst_sig.c, tst_tmpdir.c), and how "make check" and ./test-dll run it. The only real bug is that it ignores the child's exit status; the unchanged test also passed on Windows after I had removed /usr/bin/test.exe from my Cygwin. The result of waitpid() isn't checked either, but nothing makes it fail here, and the signal handling, the looping and the options are fine for this test. I found the same bug in the five other exec tests only by reading them; execl01 and execle01 even run "test" without a path in an empty temporary directory, so their exec can never work.
