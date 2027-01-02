# Bugs found in winsup/testsuite/libltp/lib/write_log.c

[README.md](../README.md) explains this.

## wlog_scan_backward() crashes if a log record has 128 bytes or more

- Line 332, low, ran on Windows.
- Problem: The 2-byte length of a record is read through plain `char`, which is signed on x86_64. If the low byte is 128 or more, reclen gets negative, cp moves beyond the end of the buffer, and memcpy() gets a negative size. Severity is only low because no test in the repository calls the `wlog_` functions; for a test that did, it would be high.
- Example: Call wlog_record_write() with a path of 76 bytes, the host "host" and a pattern of 20 bytes (allowed: 128, 8 and 64), then wlog_scan_backward(). Actual: SIGSEGV. Expected: the function is called once, with that record. With a path of 75 bytes (record of 127) it works.
- Fix: Cast both bytes to unsigned char: `reclen = (unsigned char) cp[-2] * 256 + (unsigned char) cp[-1];`. Or delete write_log.c, write_log.h and the line in Makefile.am, because nothing uses them, which removes all bugs in this list.
- Run: `./run libltp-write_log/longrec.c`
- Printed:

		BUG: path of 76 bytes (record of 128): wlog_scan_backward() died of signal 11, expected: 1 correct record

## wlog_scan_backward() goes on after WLOG_STOP_SCAN if the log exceeds 32 KB

- Line 364, low, ran on Windows.
- Problem: If the callback returns WLOG_STOP_SCAN, `break` only leaves the inner loop. The outer loop then reads the previous 32 KB block and takes its end for the end of a record, though it is usually in the middle of one. So the callback gets more records, often with garbage in them, and a garbage length can overflow albuf; severity is low only because no test calls the function.
- Example: Write 2000 records of 74 bytes, then call wlog_scan_backward() with a function that always returns WLOG_STOP_SCAN. Actual: it is called 4 times, the third time with w_offset 0 and a path of 2 bytes, which was never written. Expected: one call.
- Fix: Replace the `break` after the comparison with WLOG_STOP_SCAN by `return 0`.
- Run: `./run libltp-write_log/stopscan.c`
- Printed:

		BUG: the function returned WLOG_STOP_SCAN, but was called 4 times, expected: once

## wlog_rec_pack() loses paths of 128 bytes, patterns of 64 bytes, and large pids

- Line 404, low, ran on Windows.
- Problem: The bit fields of struct wlog_rec_disk in libltp/include/write_log.h are too narrow: w_pathlen has 7 bits for up to 128, w_patternlen 6 bits for up to 64, and w_pid 17 bits, while Cygwin's pids go up to 4194303. So the longest allowed path or pattern is stored with length 0, and a pid of 131072 or more loses its high bits. The comment above the struct says that the length fields must hold these maximums; no test calls the functions.
- Example: Write a record with a path of WLOG_MAX_PATH (128) bytes and w_pid 200000, and read it back with wlog_scan_backward(). Actual: w_pathlen 0, an empty path, and pid 68928. Expected: 128 bytes and pid 200000. A pattern of WLOG_MAX_PATTERN (64) bytes also comes back empty.
- Fix: In write_log.h, widen w_pid to 32 bits, w_pathlen to 8 and w_patternlen to 7, and shrink w_extra2 to match.
- Run: `./run libltp-write_log/fields.c`
- Printed:

		BUG: a path of 128 bytes came back with 0 bytes

## wlog_record_write() ignores that write() failed and returns a wrong offset

- Line 234, low, ran on Windows.
- Problem: The results of write() and lseek() aren't checked. If appending fails, e.g. because the disk is full, the function returns the old position minus the length of the record that it didn't write, and sets no error. That offset can be the one of an older record, which the caller's later update would overwrite. LTP's current version checks these calls and returns -1; no test here calls the function.
- Example: Open /dev/full with wlog_open() and append a record of 54 bytes (with its length). Actual: wlog_record_write() returns -54. Expected: -1 and a message in Wlog_Error_String.
- Fix: Check write() and lseek() in both branches, fill Wlog_Error_String and return -1, as the current LTP does in testcases/kernel/fs/doio/write_log.c.
- Run: `./run libltp-write_log/writefail.c`
- Printed:

		BUG: no space on the device, but wlog_record_write() returned -54, expected: -1 (errno No space left on device)

## What else was checked

I checked every function and write_log.h, and ran the programs against the real libltp.a on Windows; they also show the bugs on Linux, and a copy with the fixes passes there. Important: nothing in winsup/ calls the `wlog_` functions, the file is only compiled into libltp.a, so no test is affected today, all severities are low, and deleting write_log.c, write_log.h and the line in Makefile.am is the simplest fix. Not bugs: the handling of records across block boundaries, the offsets returned with O_APPEND and a second writer, and overwriting records in place, all tested with 5000 records (sane.c). The first two bugs are also in the current LTP and xfstests, the third in the current LTP, whose write_log.h is the same except for comments and one prototype.
