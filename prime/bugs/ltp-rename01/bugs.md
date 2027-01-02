# Bugs found in winsup/testsuite/winsup.api/ltp/rename01.c

[README.md](../README.md) explains this.

## rename01 passes if renaming back fails or crashes, because tst_brk() drops late errors

- Line 178, medium, ran on Windows.
- Problem: At the end of each round, the test renames the file and the directory back, and calls tst_brkm (TBROK, ...) if that fails. But tst_brk() in winsup/testsuite/libltp/lib/tst_res.c only reports an error if Tst_count < TST_TOTAL, and by then both test cases have reported, so it prints nothing, doesn't change the exit status, and the test ends with 0. The handler for unexpected signals in tst_sig.c calls tst_brkm(), too, so even a SIGSEGV in these two rename() calls or in cleanup() counts as a pass.
- Example: Run rename01 -i 3 with a rename() that fails with EACCES, or crashes, when renaming back in the first round. Actual: the test stops after 1 of 3 rounds, without any message, and exits with 0. Expected: a BROK line and an exit status other than 0.
- Fix: In tst_brk() in winsup/testsuite/libltp/lib/tst_res.c, call tst_res (ttype, fname, tmesg) always, without "if ( Tst_count < TST_TOTAL )", as later versions of LTP do. With that change in a copy, all three cases fail as expected, and the normal run still passes; the other tests weren't run with it.
- Also in: ltp/mmap02.c, ltp/mmap03.c, ltp/mmap04.c, ltp/mmap05.c, ltp/mkdir08.c, ltp/close08.c, ltp/creat03.c, ltp/creat09.c, ltp/dup01.c, ltp/lseek09.c, ltp/open03.c, ltp/read04.c, ltp/rename02.c, ltp/symlink02.c, ltp/symlink04.c, ltp/symlink05.c
- Run: `./run ltp-rename01/reset.c`
- Printed:

		BUG: rename01 -i 3 passes with a good rename() (expected: passes), passes if renaming the file back fails (expected: fails), passes if renaming the directory back fails (expected: fails), and passes if it crashes (expected: fails)

## rename01 never checks that the old directory is gone after rename()

- Line 163, medium, ran on Windows.
- Problem: The check that the old name doesn't exist anymore always looks for fname, the old file, also in the second test case, which renames a directory. The first test case has already renamed that file, so the check can't fail for the directory. If rename() left the old directory behind, the test would still pass.
- Example: Run rename01 with a rename() that leaves the old name of a directory behind. Actual: "PASS : functionality is correct for renaming a directory", exit status 0. Expected: "FAIL : the old directory still exists", as it does for a file.
- Fix: Call stat (TC[i].name1, &buf1) instead of stat (fname, &buf1). With that change in a copy, the test fails in both cases, as it should.
- Run: `./run ltp-rename01/olddir.c`
- Printed:

		BUG: rename01 fails if an old file stays (expected: fails), and passes if an old directory stays (expected: fails)

## rename01 -c N often fails although rename() works, because SIGCHLD counts as unexpected

- Line 200, low, ran on Windows.
- Problem: The comment at the top of the file documents -c n, which forks n - 1 more copies in TEST_PAUSE. But setup() calls tst_sig() with NOFORK, so the first process treats SIGCHLD as an unexpected signal, and reports BROK if a copy ends before it does. If the signal comes during cleanup(), cleanup() runs twice, and warns that the temporary directory is gone.
- Example: rename01 -c 4 -i 20. Actual: "BROK : Unexpected signal 20 received." and exit status 2 in about half of the runs; with -c 2 alone, 1 of 8 runs ended with status 4. Expected: always exit status 0. "make check" doesn't use -c.
- Fix: In tst_sig() in winsup/testsuite/libltp/lib/tst_sig.c, skip SIGCLD if fork_flag == FORK || STD_COPIES > 1, which fixes all tests at once. With that change in a copy, 0 of 10 runs failed.
- Also in: ltp/mkdir08.c, ltp/read04.c
- Run: `T=60 ./run ltp-rename01/copies.c`
- Printed:

		BUG: 6 of 10 runs of rename01 -c 4 -i 20 failed (expected: 0)

## What else was checked

I read the whole test and the parts of libltp that it uses, compared them with upstream's main and with later versions of LTP, and ran the real test on Windows with a deliberately broken rename(), then again with fixed copies, which gave the right results. These suspicions were wrong: 200 rounds in a row, -f, -I and a temporary directory on FAT32 all pass, the inode number stays the same after renaming there, and a failed setup is reported. Some messages have small mistakes, such as the file's name instead of the directory's in line 232, but they don't change the result. The files listed as having the same bugs were only checked by reading, and I didn't run the whole test suite with the changed tst_brk(), which may reveal errors in other tests that are silent now.
