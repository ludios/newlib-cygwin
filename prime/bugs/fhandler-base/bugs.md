# Bugs found in winsup/cygwin/fhandler/base.cc

[README.md](../README.md) explains this.

## read() and write() of 4 GB or more: only the low 32 bits of the length count

- Line 200, high, ran on Windows.
- Problem: raw_read() and raw_write() pass the size_t length to NtReadFile() and NtWriteFile(), which take a ULONG. So a length of exactly 4 GB becomes 0, and read() returns 0, which means end of file. Any loop that reads a larger file with the remaining size as the length gets there and stops early: with 5 GB, the first read() returns 1 GB and the second, for the remaining 4 GB, returns 0.
- Example: read (fd, buf, 4UL << 30) on a file of 10 bytes returns 0; Linux returns 10. write (fd, buf, 4UL << 30) to a file returns 0, too. Linux limits each call to 0x7ffff000 bytes.
- Fix: Limit len to 0x7ffff000, as Linux does, at the beginning of raw_read() and raw_write(), and in pread() and pwrite() of disk_file.cc. Tried for read() with a changed DLL: it works.
- Also in: fhandler/disk_file.cc, fhandler/pipe.cc
- Run: `./run fhandler-base/read_4g.c`
- Printed:

		BUG read () of 4 GB from a file of 10 bytes: 0; expected 10

## writev() of 2 to 4 GB writes behind its buffer and fails with EFAULT

- Line 1120, medium, ran on Windows.
- Problem: writev() copies all buffers into one, but counts the remaining bytes in an int, which becomes negative from 2 GB on. So the first memcpy() gets a huge length, and overwrites whatever memory follows the internal buffer until it hits an invalid page. readv() stores the length of each piece in an int as well (line 1072), so by the code, one buffer of 2 GB or more that gets filled has the same problem.
- Example: writev (fd, iov, 2) with two buffers of 1 GB each, which are part of a larger array: -1 with EFAULT, and the page behind the internal buffer is overwritten. Linux writes 2147479552 bytes.
- Fix: Make nbytes in writev() and frag in readv() and writev() ssize_t. (Tried.)
- Run: `T=60 ./run fhandler-base/writev_2g.c`
- Printed:

		BUG writev () of 1 GB + 1 GB to /dev/null: -1, Bad address; expected 2147483648 (Linux: 2147479552) / BUG the byte behind the internal buffer is 120; expected 0

## open(O_RDONLY | O_APPEND) checks write permission instead of read permission on FIFOs

- Line 324, medium, ran on Windows.
- Problem: device_access_denied() treats O_APPEND like O_WRONLY, and only asks for read permission if nothing else was asked for. So with O_RDONLY | O_APPEND, a FIFO or device file that may only be written can be read, and one that may only be read can't be opened. For a FIFO, this check is the only one, because its mode isn't in the ACL of the file.
- Example: mkfifo f; chmod 0200 f; open ("f", O_RDONLY | O_NONBLOCK | O_APPEND) succeeds, and read() returns what others write. Linux: EACCES. With chmod 0400, the same open() fails with EACCES; Linux opens it.
- Fix: Derive the mode from flags & O_ACCMODE alone: R_OK | W_OK for O_RDWR, W_OK for O_WRONLY, else R_OK. (Tried.)
- Run: `./run fhandler-base/fifo_append.c`
- Printed:

		BUG O_RDONLY | O_APPEND with mode 0200: opened; expected Permission denied /    it reads "secret" from the FIFO

## open() and access() of FIFOs and device files ignore supplementary groups

- Line 379, medium, ran on Windows.
- Problem: fhaccess() compares the group of such a file only with the primary group of the process. Somebody who has access through one of their other groups falls into the "other" class and gets EACCES. On Windows, the primary group is usually "None" or "Domain Users", so sharing a FIFO by group hardly ever works.
- Example: A FIFO with owner SYSTEM, group Users (545) and mode 0660, and a process that is in Users, but not as its primary group: open() and access (R_OK) fail with EACCES. A regular file with the same permissions can be opened, as on Linux.
- Fix: In the three group comparisons of fhaccess(), also accept the group if CheckTokenMembership() says so for its SID, as sec/acl.cc does. Tried with a changed DLL: it works. Calling check_file_access() instead would be wrong, because the ACL of a FIFO doesn't reflect its mode.
- Run: `ADMIN=1 ./run fhandler-base/fifo_group.c`
- Printed:

		BUG open () of the FIFO: Permission denied; expected success

## fsync() and fdatasync() fail with EACCES on a descriptor opened read-only

- Line 1896, medium, ran on Windows.
- Problem: FlushFileBuffers() needs a handle with write access, and fsync() passes its error ERROR_ACCESS_DENIED on. On Linux, fsync() works with any descriptor of a file. For example, "sync FILE" of coreutils always fails because of this.
- Example: fd = open ("file", O_RDONLY); fsync (fd) returns -1 with EACCES; Linux returns 0. "sync s.txt" prints: sync: error syncing 's.txt': Permission denied
- Fix: On ERROR_ACCESS_DENIED with an O_RDONLY descriptor, open the file again by its handle (pc.init_reopen_attr()) with FILE_WRITE_DATA | SYNCHRONIZE and flush that. If this isn't permitted, keep the error, because nothing was flushed. (Tried.)
- Run: `./run fhandler-base/fsync_rdonly.c`
- Printed:

		BUG fsync () of an O_RDONLY descriptor: -1, Permission denied; expected 0

## fcntl(F_SETLK) writes to the caller's struct flock and accepts invalid lock types

- Line 1519, medium, ran on Windows. The list has it at winsup/cygwin/flock.cc:960, because [that file](../flock/bugs.md) has the same bug.
- Problem: fcntl() masks l_type and adds its internal flag F_POSIX or F_OFD directly in the structure of the program. So a const struct flock leads to EFAULT, and after F_SETLK, l_type has another value than the program stored. Because of the mask, an invalid l_type such as 77 is taken as F_RDLCK instead of failing with EINVAL.
- Example: static const struct flock fl = { .l_type = F_WRLCK }; fcntl (fd, F_SETLK, &fl) returns -1 with EFAULT; Linux returns 0. With a writable one, l_type is 66 afterwards, not F_WRLCK (2).
- Fix: Copy the structure, return EINVAL unless l_type is F_RDLCK, F_WRLCK or F_UNLCK, lock with the copy, and copy it back only after a successful F_GETLK or F_OFD_GETLK. Tried for F_SETLK with a changed DLL: it works.
- Run: `./run fhandler-base/setlk_const.c`
- Printed:

		BUG F_SETLK with a const struct flock: -1, Bad address; expected 0 / BUG l_type after F_SETLK: 66; expected F_WRLCK, 2

## pread() and pwrite() fail with ESPIPE on /proc files, disks and /dev/zero

- Line 1288, medium, ran on Windows.
- Problem: Only fhandler_disk_file has its own pread() and pwrite(); everything else gets those of fhandler_base, which always fail with ESPIPE. But files in /proc, raw disks such as /dev/sda, /dev/zero, /dev/null and /dev/urandom can be read and seeked. On Linux, pread() works on all of them, and programs often use it for /proc files.
- Example: fd = open ("/proc/self/stat", O_RDONLY); pread (fd, buf, 10, 0) returns -1 with ESPIPE; Linux returns 10.
- Fix: Let the base functions do what fhandler_disk_file does in text mode: remember the position, lseek(), read() or write(), and lseek() back. If lseek() fails, they fail with its ESPIPE.
- Run: `./run fhandler-base/pread_devices.c`
- Printed:

		BUG pread (/proc/self/stat): -1, Illegal seek; expected 10 like read ()

## F_SETFL can't switch O_DIRECT, but returns success, so dd oflag=direct fails

- Line 1508, medium, ran on Windows.
- Problem: F_SETFL silently ignores every flag except O_APPEND and O_NONBLOCK. Programs that use O_DIRECT switch it off before they write a last piece that isn't a multiple of the sector size. Here that seems to work, but the write then fails with EINVAL.
- Example: dd if=8893-byte-file of=out oflag=direct bs=64k prints "dd: error writing 'dd.out': Invalid argument" and writes nothing; on Linux it works.
- Fix: Accept O_DIRECT in F_SETFL for disk files: if it changes, open the file again by its handle with or without FILE_NO_INTERMEDIATE_BUFFERING, copy the file position, and replace the handle.
- Run: `./run fhandler-base/setfl_direct.c`
- Printed:

		BUG F_SETFL without O_DIRECT: 0, and O_DIRECT is then on; expected 0 and off / BUG write () of 10 bytes after that: -1, Invalid argument; expected 10

## write() from untouched MAP_NORESERVE memory fails with EACCES or EFAULT

- Line 269, medium, ran on Windows.
- Problem: Pages of a MAP_NORESERVE mapping are only committed when the program touches them, and the Windows kernel doesn't do that. raw_read() therefore commits them and tries again, but raw_write() doesn't. So writing a part of such a mapping that the program never touched fails, instead of writing zeros.
- Example: m = mmap (NULL, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0); write (fd, m, 10) returns -1 with EACCES on a file; Linux returns 10. On a pipe, the error is EFAULT.
- Fix: In raw_write(), on STATUS_ACCESS_VIOLATION or STATUS_INVALID_USER_BUFFER, call mmap_is_attached_or_noreserve(), and try once more if it returns MMAP_NORESERVE_COMMITED. This works for files with a changed DLL; pwrite() in disk_file.cc and raw_write() in pipe.cc need the same.
- Also in: fhandler/disk_file.cc, fhandler/pipe.cc
- Run: `./run fhandler-base/write_noreserve.c`
- Printed:

		BUG write () to a file of untouched MAP_NORESERVE memory: -1, Permission denied; expected 10

## write() in text mode returns -1 although it has written a part of the data

- Line 1016, medium, ran on Windows.
- Problem: In text mode, write() converts and writes pieces of 1024 bytes. If a later piece fails, e.g. with EAGAIN or ENOSPC, it returns -1, although the earlier ones have been written. A program that then tries again writes them twice.
- Example: write() of 200000 bytes to an empty nonblocking pipe after setmode (fd, O_TEXT) returns -1 with EAGAIN, but 65536 bytes are in the pipe. It has to return 65536.
- Fix: Return -1 only if res is still 0, and otherwise the number of bytes that the complete pieces contained. (Tried.)
- Run: `./run fhandler-base/text_partial.c`
- Printed:

		BUG write () of 200000 bytes to a nonblocking pipe: -1, Resource temporarily unavailable; but 65536 bytes are in the pipe

## read() in text mode loses a final '\r', or invents a byte after it

- Line 913, medium, ran on Windows.
- Problem: If the last byte read is '\r', read() in text mode looks at the next byte. At the end of the file there is none, and the '\r' gets lost. If that second read fails, e.g. with EAGAIN, the test "c1len <= 0" doesn't notice, because c1len is an unsigned -1, so an uninitialized byte of the stack is kept and returned by the next read().
- Example: A file "abc\r" read with O_TEXT gives 3 bytes instead of 4. If a nonblocking text-mode pipe contains "a\r", the next read() from the then empty pipe returns 1 and a garbage byte instead of -1 with EAGAIN.
- Fix: Write `"if ((ssize_t) c1len <= 0) *dst++ = *src;"`, so that the '\r' is returned if nothing follows it. (Tried.)
- Run: `./run fhandler-base/text_cr.c`
- Printed:

		BUG the next read () from the empty pipe: 1, No error, byte 0; expected -1, Resource temporarily unavailable

## fcntl(F_SETFL) has no effect on duplicates of the descriptor

- Line 1510, medium, ran on Windows.
- Problem: The flags are in the fhandler, and each descriptor has its own copy. So O_NONBLOCK or O_APPEND that is set with one descriptor isn't set for those made by dup(), and, as the flags aren't in shared memory, also not for those of other processes. According to POSIX, they belong to the open file, which all of them share.
- Example: pipe (p); d = dup (p[0]); fcntl (d, F_SETFL, O_NONBLOCK); read (p[0], &c, 1) waits forever. On Linux, it fails with EAGAIN.
- Fix: There is no small fix: O_APPEND and O_NONBLOCK would have to be in memory that all descriptors and processes of an open file share. As a start, F_SETFL could also set them in the descriptors of its own process that have the same unique_id.
- Run: `./run fhandler-base/setfl_dup.c`
- Printed:

		BUG O_NONBLOCK of the other descriptor: off; expected on

## fcntl(F_GETFL) also returns O_CREAT, O_TRUNC, O_EXCL, O_NOCTTY and O_CLOEXEC

- Line 1499, medium, ran on Windows.
- Problem: F_GETFL returns everything that was passed to open(). POSIX and Linux only return the access mode and the status flags. If a program uses the result to open the file again in the same way, O_TRUNC deletes its contents.
- Example: fd = open (f, O_RDWR | O_CREAT | O_TRUNC, 0600); write (fd, "data", 4); open (f, fcntl (fd, F_GETFL)): the file is empty then. On Linux, it still has 4 bytes.
- Fix: Return get_flags () & ~(O_CREAT | O_EXCL | O_TRUNC | O_NOCTTY | O_CLOEXEC) for F_GETFL. (Tried.)
- Run: `./run fhandler-base/getfl_flags.c`
- Printed:

		BUG F_GETFL after O_RDWR|O_CREAT|O_TRUNC|O_NOCTTY has O_CREAT O_TRUNC O_NOCTTY; expected none of these

## close() of a terminal keeps its flock() lock while another descriptor is open

- Line 1320, low, ran on Windows. The list has it at winsup/cygwin/flock.cc:409, because [that file](../flock/bugs.md) has the same bug.
- Problem: All descriptors of a terminal in a process share an archetype, and close_with_arch() returns early unless the last one is closed. Only after that does it call cleanup(), which deletes the locks. So a lock of a closed descriptor stays, and nobody can release it anymore.
- Example: a = open (tty); b = open (tty); flock (a, LOCK_EX); close (a); flock (b, LOCK_EX | LOCK_NB) fails with EAGAIN; on Linux it succeeds.
- Fix: Before the "return 0" for an archetype that stays open, call del_my_locks (on_close) if unique_id is set. (Tried.)
- Run: `./run fhandler-base/flock_tty.c`
- Printed:

		BUG flock () after closing the descriptor that had the lock: -1, Resource temporarily unavailable; expected 0

## write() of an invalid pointer to a file fails with EACCES, not EFAULT

- Line 275, low, ran on Windows.
- Problem: If the kernel can't read the buffer, NtWriteFile() on a file returns STATUS_INVALID_USER_BUFFER, which becomes Windows error 1784. The table in errmap.h has no errno for that, so it becomes EACCES, the value for unknown errors. "Permission denied" misleads whoever looks for the cause.
- Example: write (fd, (void `*)` 8, 10) to a file returns -1 with EACCES; Linux sets EFAULT. pwrite() does the same.
- Fix: In winsup/cygwin/local_includes/errmap.h, line 1793, map 1784 (ERROR_INVALID_USER_BUFFER) to EFAULT. (Tried.)
- Also in: fhandler/disk_file.cc
- Run: `./run fhandler-base/write_efault.c`
- Printed:

		BUG write () of an invalid address to a file: -1, Permission denied; expected -1, Bad address

## write() of 2 GB or more in text mode returns 0 and writes nothing

- Line 977, low, ran on Windows.
- Problem: The text-mode part of write() stores the length in an int. From 2 GB on, that is negative, so the loop never runs and write() returns 0 without an error. A program that tries again with the rest of the data loops forever.
- Example: write (fd, buf, 2UL << 30) after setmode (fd, O_TEXT) returns 0. It should write at least a part.
- Fix: Make left_in_data ssize_t. (Tried.)
- Run: `./run fhandler-base/text_2g.c`
- Printed:

		BUG write () of 2 GB in text mode to a nonblocking pipe: 0, No error; expected what fits

## read() in text mode mishandles the byte it read ahead after a '\r'

- Line 919, low, ran on Windows.
- Problem: If the last byte of a read() is '\r', the byte after it is kept in the fhandler, and the next read() returns it alone and without conversion. So "\r\r\n" is converted or not depending on the size of the buffer. After dup(), the duplicate skips that byte, and after fork(), both the parent and the child get it.
- Example: "a\r\r\nb" read with O_TEXT gives 4 bytes with a large buffer, and 5 with a buffer of 2. After reading 3 bytes of "ab\rcdef", a duplicate reads 'd' instead of 'c'.
- Fix: If the file can be seeked, move its position back by one byte instead of keeping the byte. Otherwise, put the kept byte at the start of the buffer, read the rest behind it, and then convert all of it.
- Run: `./run fhandler-base/text_lookahead.c`
- Printed:

		BUG "a\r\r\nb" has 4 bytes if read at once, 5 if read two by two; expected the same

## readv() leaks its buffer if a handler calls siglongjmp() or the thread is cancelled

- Line 1056, low, ran on Windows.
- Problem: With more than one buffer, readv() and writev() allocate one of the total size and free it at the end. If the read or write waits, and a signal handler leaves it with siglongjmp() or the thread is cancelled, they never get there. Each time, as many bytes are lost as the call was to transfer.
- Example: readv() of 2 x 4 MB from an empty pipe, which a SIGALRM handler leaves with siglongjmp(): 8 MB lost each time; on Linux nothing.
- Fix: Keep the buffer in the thread's `_my_tls.locals`, so that the next readv() or writev() of the thread, or its end, can free one that was left behind.
- Run: `CC_ARGS=-lpsapi ./run fhandler-base/readv_cancel.c`
- Printed:

		BUG 8472985 bytes lost for each readv () that a handler left with siglongjmp (); expected about 0

## posix_fadvise() returns -1 instead of an error number for devices

- Line 1858, low, ran on Windows.
- Problem: posix_fadvise() returns what fadvise() returns, and that has to be an error number, as in fhandler_disk_file and the pipe. But the one in fhandler_base sets errno and returns -1. A program that passes the result to strerror() gets "Unknown error -1".
- Example: posix_fadvise (open ("/dev/null", O_RDONLY), 0, 0, POSIX_FADV_SEQUENTIAL) returns -1; Linux returns 0.
- Fix: Return 0 for a valid advice, as Linux does for devices, and EINVAL for an invalid one, without touching errno.
- Run: `./run fhandler-base/fadvise_errno.c`
- Printed:

		BUG posix_fadvise (/dev/null): -1 (Unknown error -1); expected 0 (No error)

## futimens() and utimensat() fail with EINVAL on pipes, terminals and /dev/null

- Line 1881, low, ran on Windows.
- Problem: utimens() of fhandler_base fails for everything that has no file on a disk, while fchmod() and fchown() next to it just succeed. So "touch /dev/null" fails. On Linux, whoever may write to the device or pipe may set its times to the current time.
- Example: utimensat (AT_FDCWD, "/dev/null", NULL, 0) returns -1 with EINVAL; Linux returns 0. "touch /dev/null" prints: touch: setting times of '/dev/null': Invalid argument
- Fix: Return 0 instead of EINVAL, as fchmod() and fchown() of fhandler_base do.
- Run: `./run fhandler-base/futimens_dev.c`
- Printed:

		BUG utimensat ("/dev/null", NULL): -1, Invalid argument; expected 0

## What else was checked

I read all of base.cc, its callers and the fork's archetype changes, in which I found no bug, and compared about 150 calls with Linux; all bugs listed here ran with the unchanged DLL, and where a fix says "tried", a changed DLL confirmed it. These suspicions were wrong: SEEK_HOLE beyond the end of the file, SEEK_DATA missing unflushed mapped pages, O_DIRECT reads at the end of a file, O_APPEND positions, handle leaks in fstatvfs() and open(), and SIGBUS from read() behind the end of a mapping. I saw two bugs that belong to pipe.cc: after a thread was cancelled while it waited in read() on a pipe, every later read() on that pipe fails with EACCES, probably because nobody handles the abandoned pipe_mtx, and read() with a length of 4 GB hangs. I didn't test files of more than 4 GB (too much memory), nor tapes and NFS.
