# Tests

[Known bugs in winsup](../Known%20bugs%20in%20winsup.md) explains this list.

## winsup/testsuite/winsup.api/ltp/symlink01.c

[Programs and details](../../prime/bugs/ltp-symlink01/bugs.md)

- 607 (high): symlink01 never runs any of its open() tests (open01). Fix: Set TST_TOTAL to sizeof(test_objects)/sizeof(struct all_test_cases); starting the loop at 0 would still be 1 short, because the table has an unused third entry for link. Also change the -1 in line 443 back to 1: open() with O_CREAT|O_EXCL on a symbolic link fails with EEXIST on Cygwin today, and with both changes all 5 cases pass. [open-never-run.c]
- 1208 (high): The test that stat() fails with ELOOP can never fail (stat04 case 3). Fix: In the else branch of the STAT case in do_ELOOP(), call tst_resm(TFAIL, ...) without the condition around it, as the other branches do. [eloop-always-passes.c]
- 1784 (medium): The utime() test passes even if utime() changes nothing (utime01 case 1). Fix: Replace the calculation with "if (statter.st_atime == utimes.actime && statter.st_mtime == utimes.modtime)". With that, the case passes with the real utime() and fails with the broken one. [utime-noop-passes.c]
- 1830 (medium): The rename() tests don't notice that the old symbolic link still exists (rename01). Fix: Use lstat() for the check of the old name, and move that check before "else if (pts_at_object)", so that it applies to both cases. [rename-keeps-old-passes.c]
- 835 (low): The PATH_MAX tests of symlink() and readlink() only test the length of a component. Fix: Build the path from short components, e.g. "./", and on Cygwin make it longer than the real limit of 32K instead of PATH_MAX+1, with larger buffers for full_path and scratch. [path-max.c]

## winsup/testsuite/winsup.api/ltp/rename01.c

[Programs and details](../../prime/bugs/ltp-rename01/bugs.md)

- 178 (medium): rename01 passes if renaming back fails or crashes, because tst_brk() drops late errors. Fix: In tst_brk() in winsup/testsuite/libltp/lib/tst_res.c, call tst_res (ttype, fname, tmesg) always, without "if ( Tst_count < TST_TOTAL )", as later versions of LTP do. With that change in a copy, all three cases fail as expected, and the normal run still passes; the other tests weren't run with it. Also in ltp/close08.c, ltp/creat03.c, ltp/creat09.c, ltp/dup01.c, ltp/lseek09.c, 11 more. [reset.c]
- 163 (medium): rename01 never checks that the old directory is gone after rename(). Fix: Call stat (TC[i].name1, &buf1) instead of stat (fname, &buf1). With that change in a copy, the test fails in both cases, as it should. [olddir.c]
- 200 (low): rename01 -c N often fails although rename() works, because SIGCHLD counts as unexpected. Fix: In tst_sig() in winsup/testsuite/libltp/lib/tst_sig.c, skip SIGCLD if fork_flag == FORK || STD_COPIES > 1, which fixes all tests at once. With that change in a copy, 0 of 10 runs failed. Also in ltp/mkdir08.c, ltp/read04.c. [copies.c]

## winsup/testsuite/winsup.api/ltp/getpgid01.c

[Programs and details](../../prime/bugs/ltp-getpgid01/bugs.md)

- 97 (high): The test getpgid01 always exits with 0, even if getpgid() fails, lies or crashes. Fix: In the parent, report TPASS if ex_stat is 0 and TFAIL otherwise, and call tst_exit() instead of exit(0); also set TST_TOTAL to 4. Tried on a copy of the test: it then fails with all three broken versions and still passes with the real getpgid(), while without the change of TST_TOTAL it still misses the crash. Also reported for ltp/pipe10.c:131, ltp/getppid02.c:107. Also in ltp/alarm03.c, ltp/alarm07.c. [never-fails.c]

## winsup/testsuite/winsup.api/ltp/pipe10.c

[Programs and details](../../prime/bugs/ltp-pipe10/bugs.md)

- 116 (medium): pipe10 reports PASS if read() or write() transfers only some bytes, or none. Fix: Check for "written != length" in line 101 and "red != written" in line 116. A pipe delivers 26 bytes that are already in it at once, so this can't fail for no reason. Also in ltp/pipe01.c. [short.c]
- Listed elsewhere: 131 (ltp/getpgid01.c:97, never-fails.c).

## winsup/testsuite/winsup.api/ltp/getppid02.c

[Programs and details](../../prime/bugs/ltp-getppid02/bugs.md)

- Listed elsewhere: 107 (ltp/getpgid01.c:97, never-fails.c).

## winsup/testsuite/winsup.api/ltp/execl01.c

[Programs and details](../../prime/bugs/ltp-execl01/bugs.md)

- 221 (low): execl01 -c N fails, because its copies remove each other's temporary directory. Fix: Call tst_tmpdir() after TEST_PAUSE in setup(), as LTP itself has done since 2012 at the latest; with that, 0 of 10 runs failed. If the first bug is fixed with /bin/sh, the test needs no temporary directory at all, so tst_tmpdir() and tst_rmdir() can go instead. Also in ltp/execle01.c, ltp/execlp01.c, ltp/execv01.c, ltp/execve01.c, ltp/execvp01.c. [copies.c]
- Listed elsewhere: 186 (ltp/execve01.c:186, never-fails.c).

## winsup/testsuite/winsup.api/ltp/execle01.c

[Programs and details](../../prime/bugs/ltp-execle01/bugs.md)

- Listed elsewhere: 175 (ltp/execve01.c:186, never-fails.c).

## winsup/testsuite/winsup.api/ltp/execlp01.c

[Programs and details](../../prime/bugs/ltp-execlp01/bugs.md)

- Listed elsewhere: 184 (ltp/execve01.c:186, never-fails.c).

## winsup/testsuite/winsup.api/ltp/execv01.c

[Programs and details](../../prime/bugs/ltp-execv01/bugs.md)

- Listed elsewhere: 182 (ltp/execve01.c:186, never-fails.c).

## winsup/testsuite/winsup.api/ltp/execve01.c

[Programs and details](../../prime/bugs/ltp-execve01/bugs.md)

- 186 (high): execve01 passes even if execve() always fails or runs the wrong program. Fix: Run a program that exits with a status that is no errno, and that "make check" has, e.g. execve("/usr/bin/sh", {"sh", "-c", "exit $EXECVE01", 0}, {"EXECVE01=200", 0}), and only pass if WIFEXITED(status) && WEXITSTATUS(status) == 200. Checking for the status of /usr/bin/test without arguments isn't enough, because that is 1, the same as EPERM; prime/bugs/ltp-execve01/fixed.c has this fix, and never-fails.c prints ok for it with -DFIXED in CC_ARGS. Also reported for ltp/execl01.c:186, ltp/execle01.c:175, ltp/execlp01.c:184, ltp/execv01.c:182, ltp/execvp01.c:185. [never-fails.c]

## winsup/testsuite/winsup.api/ltp/execvp01.c

[Programs and details](../../prime/bugs/ltp-execvp01/bugs.md)

- Listed elsewhere: 185 (ltp/execve01.c:186, never-fails.c).

## winsup/testsuite/libltp/lib/write_log.c

[Programs and details](../../prime/bugs/libltp-write_log/bugs.md)

- 332 (low): wlog_scan_backward() crashes if a log record has 128 bytes or more. Fix: Cast both bytes to unsigned char: `reclen = (unsigned char) cp[-2] * 256 + (unsigned char) cp[-1];`. Or delete write_log.c, write_log.h and the line in Makefile.am, because nothing uses them, which removes all bugs in this list. [longrec.c]
- 364 (low): wlog_scan_backward() goes on after WLOG_STOP_SCAN if the log exceeds 32 KB. Fix: Replace the `break` after the comparison with WLOG_STOP_SCAN by `return 0`. [stopscan.c]
- 404 (low): wlog_rec_pack() loses paths of 128 bytes, patterns of 64 bytes, and large pids. Fix: In write_log.h, widen w_pid to 32 bits, w_pathlen to 8 and w_patternlen to 7, and shrink w_extra2 to match. [fields.c]
- 234 (low): wlog_record_write() ignores that write() failed and returns a wrong offset. Fix: Check write() and lseek() in both branches, fill Wlog_Error_String and return -1, as the current LTP does in testcases/kernel/fs/doio/write_log.c. [writefail.c]
