# Bugs found in winsup/testsuite/winsup.api/ltp/symlink01.c

[README.md](../README.md) explains this.

## symlink01 never runs any of its open() tests (open01)

- Line 607, high, ran on Windows.
- Problem: get_tcs_info (NULL) adds up the numbers of test cases starting at index 1, so the 5 cases of all_tcses[0] (symlink) are missing from TST_TOTAL. do_syscalltests() then looks at only 32 of the 38 entries of test_objects, and the last 6 are never reached: a disabled rename() case and all 5 cases of open01. No other test in the suite opens a file through a symbolic link, so nothing would notice if that broke.
- Example: Run symlink01 without arguments, as the test suite does. Actual: the output ends with "rename01 2 PASS" and there is no open01 line. Expected: at least the 4 enabled results of open01, which do appear with "symlink01 -T open01".
- Fix: Set TST_TOTAL to sizeof(test_objects)/sizeof(struct all_test_cases); starting the loop at 0 would still be 1 short, because the table has an unused third entry for link. Also change the -1 in line 443 back to 1: open() with O_CREAT|O_EXCL on a symbolic link fails with EEXIST on Cygwin today, and with both changes all 5 cases pass.
- Run: `./run ltp-symlink01/open-never-run.c`
- Printed:

		BUG: 0 results of open01, expected at least 4; 32 of 38 entries of test_objects are looked at

## The test that stat() fails with ELOOP can never fail (stat04 case 3)

- Line 1208, high, ran on Windows.
- Problem: If stat() on a symbolic link that points to itself doesn't fail with ELOOP, do_ELOOP() reports the error message with the type TEST_RESULT, which is TPASS at that point, instead of TFAIL. So the case passes whatever stat() does. The branches for chdir(), chmod(), utime() and open() use TFAIL correctly.
- Example: Run symlink01 with a stat() that returns 0 where it should fail with ELOOP. Actual: "stat04 3 PASS : Expected ELOOP errno from stat(2) (nested symb link), ..." and exit status 0. Expected: FAIL and exit status 1.
- Fix: In the else branch of the STAT case in do_ELOOP(), call tst_resm(TFAIL, ...) without the condition around it, as the other branches do.
- Run: `./run ltp-symlink01/eloop-always-passes.c`
- Printed:

		BUG: stat() never fails with ELOOP, and 3 of 3 cases of stat04 pass, expected 2 of 3

## The utime() test passes even if utime() changes nothing (utime01 case 1)

- Line 1784, medium, ran on Windows.
- Problem: do_utime() asks for both times to be 100 seconds later, but then only checks that the access time and the modification time have changed by the same amount. If neither changed, or both got the same wrong offset, the difference is 0 and the case passes. This is the only test in the suite that calls utime().
- Example: Run symlink01 with a utime() that returns 0 and does nothing. Actual: utime01 case 1 passes. Expected: it fails, because st_atime and st_mtime are not the requested values.
- Fix: Replace the calculation with "if (statter.st_atime == utimes.actime && statter.st_mtime == utimes.modtime)". With that, the case passes with the real utime() and fails with the broken one.
- Run: `./run ltp-symlink01/utime-noop-passes.c`
- Printed:

		BUG: utime() does nothing, and 3 of 3 cases of utime01 pass, expected 2 of 3

## The rename() tests don't notice that the old symbolic link still exists (rename01)

- Line 1830, medium, ran on Windows.
- Problem: do_rename() checks that the old name is gone with stat() instead of lstat(). That check only runs when the link points to no file, so stat() always fails there, whether the link still exists or not. If the link points to a file, the old name isn't checked at all.
- Example: Run symlink01 with a rename() that creates the new name but leaves the old one behind. Actual: both cases of rename01 pass. Expected: both fail with "rename(3) did not remove symbolic when renaming to asymbolic".
- Fix: Use lstat() for the check of the old name, and move that check before "else if (pts_at_object)", so that it applies to both cases.
- Run: `./run ltp-symlink01/rename-keeps-old-passes.c`
- Printed:

		BUG: rename() keeps the old link, and 2 of 2 cases of rename01 pass, expected 0 of 2

## The PATH_MAX tests of symlink() and readlink() only test the length of a component

- Line 835, low, ran on Windows.
- Problem: creat_path_max() builds its path of PATH_MAX+1 characters by repeating "object" without slashes, so one component has about 4000 characters. ENAMETOOLONG then comes from the limit for a component (NAME_MAX), not from the length of the path. So the cases symlink01 5 and readlink01 3 say that a path longer than PATH_MAX is refused, although Cygwin accepts one, on purpose (its limit is 32K), and its real limit is never tested.
- Example: symlink ("x", "/tmp/././ ... /link") and readlink() with the same path of 4097 characters succeed on Cygwin, while both cases report that exceeding the maximum pathname is caught. On Linux, such a path fails with ENAMETOOLONG.
- Fix: Build the path from short components, e.g. "./", and on Cygwin make it longer than the real limit of 32K instead of PATH_MAX+1, with larger buffers for full_path and scratch.
- Run: `./run ltp-symlink01/path-max.c`
- Printed:

		BUG: both cases pass, but with a path of 4097 characters (PATH_MAX is 4096) symlink() returned 0 and readlink() 1, expected -1

## What else was checked

I read the whole file, its libltp helpers and LTP's history, and ran the test on Windows, where all 31 cases that run pass, as do the open() cases with -T open01; with the fixes for the first four bugs in a copy, everything passes, and the faked broken calls are caught. These suspicions were wrong or don't matter: the indexes into test_objects are right, TMPDIR has no influence, ignored setup failures are still reported as BROK, and do_readlink() ignores the returned length, but readlink01.c checks that. I didn't list two things: do_unlink() doesn't check that the link is gone, but by my reading the next case would then fail; and "symlink01 -c 2" always fails because the copies share one directory (tst_tmpdir() comes before TEST_PAUSE), but the test suite never uses -c. Nothing is left open.
