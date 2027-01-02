# Bugs found in winsup/testsuite/winsup.api/ltp/execle01.c

[README.md](../README.md) explains this.

## execle01 passes although its execle() always fails with ENOENT and runs nothing

- Line 175, high, ran on Windows. The list has it at winsup/testsuite/winsup.api/ltp/execve01.c:186, because [that file](../ltp-execve01/bugs.md) has the same bug.
- Problem: The child calls execle("test", ...) with a relative name, but execle() doesn't search PATH, and setup() has just changed to a new, empty directory, so it always fails with ENOENT. The child then calls exit(errno), and the parent reports PASS for any child that exits (WIFEXITED, line 185) without looking at the exit status, although the comment in line 176 says that the parent will fail the test. So the test never runs a program, still passes if execle() is completely broken, and never checks that the arguments and the environment arrive.
- Example: Run execle01 without arguments. Actual: execle() returns -1 with ENOENT, and the test prints "PASS : execle - properly exec's a simple program.." and exits with 0; it does the same with an execle() that always returns -1 with ENOSYS. Expected: a program runs, and the test fails if execle() returns.
- Fix: Run a program that exists in the test installation, with an environment of its own, e.g. env = { "EXECLE01=42", NULL } and execle("/bin/sh", "sh", "-c", "exit $EXECLE01", NULL, env), and only pass if WIFEXITED(status) && WEXITSTATUS(status) == 42. Tried: it passes with the real execle() and fails with a broken one.
- Also in: ltp/execl01.c, ltp/execlp01.c, ltp/execv01.c, ltp/execve01.c, ltp/execvp01.c
- Run: `./run ltp-execle01/cannotfail.c`
- Printed:

		BUG: with a real execle(), which failed: No such file or directory, the test passes (status 0), expected: it runs a program

## What else was checked

I read the whole test, the parts of libltp that it uses, execle() in exec.cc, and LTP's current version, which checks the argument and the environment in a child program. The five sibling exec tests also passed when I replaced their exec function with one that always fails; only execl01 also uses the relative name "test", the others use /usr/bin/test, which testsuite/Makefile.am doesn't install for "make check". I suspected that a crash in execle() would also pass, but the test fails then, though only because the child's signal handler has already removed the temporary directory. With "-c N", the test can fail with a warning because all copies share and remove one temporary directory; that comes from libltp, and the test suite never passes this option, so I didn't report it as a bug.
