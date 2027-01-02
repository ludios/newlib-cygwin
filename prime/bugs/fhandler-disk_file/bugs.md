# Bugs found in winsup/cygwin/fhandler/disk_file.cc

[README.md](../README.md) explains this.

## After exec(), pread(), pwrite() and close() of an inherited descriptor use a wrong handle

- Line 1707, high, ran on Windows.
- Problem: The first pread() or pwrite() opens a second handle, prw_handle, which child processes don't inherit. fixup_after_fork() forgets it, but there is no fixup_after_exec() that does, so the new program keeps a handle value of the old one. Its pread() and pwrite() fail, or read and write another file that got this value, and its close() can close the handle of something else.
- Example: fd = open ("right.txt", O_RDWR); pread (fd, buf, 5, 0); execl (...), and in the new program pread (fd, buf, 5, 0): -1 with EBADF. After it has opened some other files, pread() returns the data of one of them, and pwrite() changes that file. Expected: both use right.txt.
- Fix: Add fhandler_disk_file::fixup_after_exec(), which sets prw_handle to NULL and calls fhandler_base::fixup_after_exec(). Tried with a changed DLL: it works. (exec_close.c shows the wrong close(), but not in every run.)
- Run: `./run fhandler-disk_file/exec_pread.c`
- Printed:

		BUG: after exec(), pread() of right.txt = -1 (errno 9), then, after opening other files, 5 'other', and pwrite() changed other0.txt; expected 5 'right' both times and no other file changed

## pread() returns garbage on a stdin that a Windows program redirected from a file

- Line 1786, high, ran on Windows.
- Problem: prw_open() opens the second handle with get_options(), which is 0 for a handle inherited from a program that isn't a Cygwin one. So the handle is asynchronous, and NtReadFile() returns STATUS_PENDING if the data isn't in the cache of Windows. pread() takes that for success and returns an uninitialized number, and Windows later writes the data and the IO_STATUS_BLOCK, which was on the stack of pread().
- Example: In cmd.exe: program.exe < big.dat, where the program calls pread (0, buf, 1048576, offset). Actual: 0, 34359725040 or other numbers, and the data only arrives after the return. Expected: 1048576 and the data.
- Fix: In prw_open(), set FILE_SYNCHRONOUS_IO_NONALERT (and SYNCHRONIZE in the access mask) whenever aio is NULL, instead of relying on get_options(). The NtOpenFile() in falloc_zero_range() needs the same. Tried for pread() with a changed DLL: it works.
- Run: `./run fhandler-disk_file/stdin_pread.c`
- Printed:

		BUG: pread() returned 0, and the last byte was 0xee, 0.3 s later 0x01; expected 1048576 and 0x01 at once

## posix_fallocate() overwrites data of a sparse file opened with O_WRONLY

- Line 1328, high, ran on Windows.
- Problem: FSCTL_QUERY_ALLOCATED_RANGES needs read access, so it fails on a descriptor opened with O_WRONLY. falloc_zero_range() ignores the error and takes the whole file for a hole. It then writes a zero byte at the start of each block of 64 KB, also into existing data.
- Example: fd = open ("sparse", O_WRONLY); posix_fallocate (fd, 0, size). Actual: it returns 0, and the first byte of every 64 KB of the data is 0. Expected: the data is unchanged.
- Fix: Open zo_handle first, with FILE_READ_DATA too, query the ranges with it, and return the error if the query fails.
- Run: `./run fhandler-disk_file/fallocate_wronly.c`
- Printed:

		BUG: posix_fallocate() = 0 set 4 bytes of the data to 0, the first one at offset 0; expected no change

## posix_fallocate() overwrites data of sparse files with more than 4096 data ranges

- Line 1326, high, ran on Windows.
- Problem: The buffer for the allocated ranges only has room for 4096 of them. If there are more, the query returns STATUS_BUFFER_OVERFLOW, which isn't treated as an error, and everything behind the last returned range counts as a hole. So posix_fallocate() writes a zero byte into each later 64 KB block of data, and by the same logic FALLOC_FL_ZERO_RANGE zeroes only the first byte of each of these blocks.
- Example: A sparse file with 4200 pieces of data, 128 KB apart; posix_fallocate (fd, 0, size) returns 0, and the first byte of the last 104 pieces is 0. Expected: the data is unchanged.
- Fix: On STATUS_BUFFER_OVERFLOW, query again from the end of the last returned range once the loop gets there.
- Run: `T=120 ./run fhandler-disk_file/fallocate_ranges.c`
- Printed:

		BUG: posix_fallocate() = 0 changed 104 of 4200 pieces of data, first number 4096, which begins with byte 0x00; expected 'd' (0x64)

## Parallel pread() or pwrite() mix up offsets if the file can't be opened again

- Line 1973, high, ran on Windows.
- Problem: If prw_open() fails, pread() and pwrite() fall back to lseek(), read() or write(), and lseek(), without any lock. Threads that do this at the same time move the file position for each other. So data silently goes to, or comes from, the wrong offset. This happens with files created without write permission, and on FAT32 with files that were deleted after open().
- Example: fd = open ("readonly", O_CREAT | O_EXCL | O_RDWR, 0444), then 4 threads call pwrite() with different offsets. Actual: each call succeeds, but about 50 of 800 blocks are missing or wrong. Expected: none. pread_threads_fat.c shows the same with pread() on a deleted file on FAT32 (620 of 4000 calls).
- Fix: Open prw_handle already in open() when reopening will be impossible later, as the comment above prw_open() suggests. At least put a lock around the fallback, which still leaves read() and write() of other threads unprotected.
- Run: `./run fhandler-disk_file/pwrite_threads.c`
- Printed:

		BUG: 46 of 800 blocks are missing or wrong, and 0 calls of pwrite() failed; expected none

## fchmod() on an O_TMPFILE file turns its descriptor into a directory

- Line 823, medium, ran on Windows. The list has it at winsup/cygwin/syscalls.cc:4936, because [that file](../syscalls/bugs.md) has the same bug.
- Problem: fhandler_base::open() (base.cc, line 726) only stores the attributes of a new file if O_CREAT is set, so for O_TMPFILE they stay INVALID_FILE_ATTRIBUTES, which has all bits set. fchmod() clears one bit, and then the value looks valid and contains FILE_ATTRIBUTE_DIRECTORY. For the same reason, link() can't remove FILE_ATTRIBUTE_HIDDEN and FILE_ATTRIBUTE_TEMPORARY, so a linked file stays hidden for Windows programs.
- Example: fd = open (".", O_TMPFILE | O_RDWR, 0600); fchmod (fd, 0644); then fstat() says 040644, ftruncate() fails with EISDIR, and linkat() with EPERM. Expected: a regular file, and success. tmpfile_hidden.c shows the attributes (0x122) after linkat() without fchmod().
- Fix: In winsup/cygwin/fhandler/base.cc, line 726, test flags & (O_CREAT | O_TMPFILE); commit c86c08e0ab41 (3.6.4) broke it. Tried with a changed DLL: it fixes both programs.
- Run: `./run fhandler-disk_file/tmpfile_fchmod.c`
- Printed:

		BUG: after fchmod (fd, 0644) = 0, st_mode is 040644, ftruncate() = -1 (Is a directory), linkat() = -1 (Operation not permitted); expected 0100644, 0 and 0

## pread() in a child or on a duplicate deletes an O_TMPFILE file

- Line 1786, medium, ran on Windows.
- Problem: get_options() of an O_TMPFILE file contains FILE_DELETE_ON_CLOSE, and prw_open() reuses it. When that second handle gets closed while the original descriptor is still open, Windows marks the file as deleted. In falloc_zero_range(), the same flag makes NtOpenFile() fail, because the access mask lacks DELETE.
- Example: fd = open (".", O_TMPFILE | O_RDWR, 0600); a child calls pread (fd, ...) and exits; then linkat() of fd fails with ENOENT, expected 0. dup(), pread() and close() of the duplicate do the same. fallocate (fd, FALLOC_FL_ZERO_RANGE, 0, 4) fails with EINVAL (tmpfile_zero.c).
- Fix: Use get_options () & ~FILE_DELETE_ON_CLOSE in prw_open() and falloc_zero_range(). (Tried.)
- Run: `./run fhandler-disk_file/tmpfile_dup.c`
- Printed:

		BUG: after pread() in a child, linkat() of the O_TMPFILE file = -1 (No such file or directory); expected 0

## Two threads calling the first pread() leak a handle that keeps the file open

- Line 1849, medium, ran on Windows.
- Problem: pread() and pwrite() test prw_handle and open it without a lock. If two threads do that at once, both open a handle, and the second overwrites the first, which is never closed. The file stays open until the process ends, and so its directory can't be renamed, for example.
- Example: Two threads call pread() on a new descriptor at the same time, then close() and rename() of the directory. Actual: EACCES after 1 or 2 rounds. Expected: 0.
- Fix: Let prw_open() open into a local variable and store it with InterlockedCompareExchangePointer(), and close its own handle if another thread was first.
- Run: `./run fhandler-disk_file/pread_leak.c`
- Printed:

		BUG: after close() in round 1, rename() of the directory fails (Permission denied), because a handle of the file is still open; expected 0

## pread() fails with EBADF while another thread uses aio_read() on the descriptor

- Line 1847, medium, ran on Windows.
- Problem: There is one prw_handle for both synchronous and asynchronous calls, and each call that needs the other kind closes it and opens a new one. A call in another thread may be about to use the closed handle. It then fails with EBADF, or uses whatever object got the value of the handle.
- Example: One thread calls pread() in a loop, another one aio_read() on the same descriptor. Actual: pread() fails with EBADF almost at once. Expected: both work.
- Fix: Keep two handles, one for synchronous and one for asynchronous calls, and close them only in close().
- Run: `./run fhandler-disk_file/aio_pread.c`
- Printed:

		BUG: call 179 of pread() = -1 (errno 9), while another thread called aio_read() 1 times; expected 4096

## pwrite() with a negative offset appends to the file, or returns a wrong count

- Line 1974, medium, ran on Windows.
- Problem: Nobody checks the offset. NtWriteFile() takes -1 as "append to the end" and -2 as "write at the position of the handle", so pwrite() writes data to the wrong place and reports success. In text mode, lseek() fails, but pwrite() then returns the old file position (res = curpos) instead of -1.
- Example: pwrite (fd, "XX", 2, -1) on a file that contains 0123456789. Actual: 2, and the file is 0123456789XX; with O_TEXT, 3. Expected: -1 with EINVAL, and an unchanged file.
- Fix: Return -1 with EINVAL at the start of pread() and pwrite() if offset < 0.
- Run: `./run fhandler-disk_file/pwrite_negative.c`
- Printed:

		BUG: pwrite (fd, "XX", 2, -1) = 2 (errno 0), and the file contains '0123456789XX'; with O_TEXT, it is 3; expected -1 with EINVAL (22), and '0123456789'

## pread() and pwrite() of 4 GB or more transfer the wrong length, or nothing

- Line 1851, medium, ran on Windows.
- Problem: NtReadFile() and NtWriteFile() take a length of 32 bits, and count is cut off to that. With exactly 4 GB, nothing is transferred, and pread() returns 0, which means end of file.
- Example: pread (fd, buf, 1UL << 32, 0) on a file with 5 bytes. Actual: 0. Expected: 5. Linux limits the length to 0x7ffff000.
- Fix: Limit count to 0x7ffff000, as Linux does, before both calls.
- Also in: fhandler/base.cc
- Run: `./run fhandler-disk_file/pread_4g.c`
- Printed:

		BUG: pread() of 0x100000000 bytes from a file with 5 bytes = 0; expected 5

## pread() returns 0 instead of data for new MAP_NORESERVE memory

- Line 1864, medium, ran on Windows.
- Problem: If NtReadFile() can't access the buffer, pread() first asks is_at_eof() whether the file is at its end. That looks at the position of prw_handle, where the previous pread() ended, not at the offset of this call. So if the previous call reached the end of the file, pread() returns 0 (end of file), instead of making the memory usable and trying again, or failing with EFAULT.
- Example: pread (fd, p, 5, 0) = 5 reads a whole file of 5 bytes, then pread (fd, p + 524288, 5, 0) into the same mapping with MAP_NORESERVE. Actual: 0. Expected: 5. Into read-only memory: 0 instead of -1 with EFAULT.
- Fix: Instead of calling is_at_eof (prw_handle), compare offset with the EndOfFile of the file.
- Run: `./run fhandler-disk_file/pread_noreserve.c`
- Printed:

		BUG: the first pread() = 5, the second one into new MAP_NORESERVE memory = 0, one into read-only memory = 0 (errno 0); expected 5, 5 and -1 (errno 14)

## pwrite() after pread() fails with EACCES on a file created read-only

- Line 1801, medium, ran on Windows.
- Problem: If the permissions no longer allow reading and writing, prw_open() opens the handle only for what the current call needs, and keeps it. The next call of the other kind uses this handle and fails. Without the first call, it would have worked with the fallback.
- Example: fd = open ("ro", O_CREAT | O_EXCL | O_RDWR, 0444); pwrite() = 3; pread() = 1; pwrite() = -1 with EACCES. Expected: 3. fchmod (fd, 0400) after open() has the same effect.
- Fix: If NtReadFile() or NtWriteFile() fails with STATUS_ACCESS_DENIED, go to non_atomic. The update of the comment above prw_open() belongs to it.
- Run: `./run fhandler-disk_file/pread_pwrite_ro.c`
- Printed:

		BUG: pwrite() = 3, pread() = 1, the next pwrite() = -1 (Permission denied); expected 3, 1 and 3

## write() after futimens() on the same descriptor doesn't update st_mtime

- Line 1616, medium, ran on Windows.
- Problem: After a program has set a time through a handle, Windows doesn't update this time anymore for writes through the same handle. So all later writes leave st_mtime as futimens() has set it, until the file is closed.
- Example: futimens (fd, {1000000000, 1000000000}); write (fd, "new data", 8); close (fd). Actual: st_mtime is 1000000000. Expected: the time of the write().
- Fix: After success, call NtSetInformationFile() once more with -2 for each time that was set, which makes Windows update it again. (Tried.)
- Run: `./run fhandler-disk_file/futimens_write.c`
- Printed:

		BUG: after futimens (1000000000) and write(), st_mtime is 1000000000; expected the current time

## FS_IOC_SETFLAGS with FS_ENCRYPT_FL loses the file position and the inheritance

- Line 2863, medium, ran on Windows.
- Problem: EncryptFileW() needs the file closed, so fs_ioc_setflags() closes the handle and opens a new one. The new one is at position 0, so the next write() overwrites the start of the file. It is also not inheritable, although FD_CLOEXEC is off, so programs started by exec() can't use the descriptor.
- Example: write (fd, "abc", 3); ioctl (fd, FS_IOC_SETFLAGS, &flags) with FS_ENCRYPT_FL added; write (fd, "def", 3). Actual: the file contains 'def'. Expected: 'abcdef'.
- Fix: Save the position with lseek (0, SEEK_CUR) before closing and restore it afterwards, and call set_no_inheritance() with close_on_exec() for the new handle.
- Run: `./run fhandler-disk_file/setflags_encrypt.c`
- Printed:

		BUG: ioctl() = 0, after writing 'def' the file contains 'def', and a program started by exec() can't use the descriptor; expected 'abcdef' and that it can

## FS_IOC_SETFLAGS with FS_COMPR_FL fails with EBADF on an O_RDWR descriptor

- Line 2811, medium, ran on Windows.
- Problem: For compression, fs_ioc_setflags() sets fh to NULL and only opens a new handle if the descriptor lacks read or write access. With O_RDWR, fh stays NULL, and NtFsControlFile() fails.
- Example: fd = open ("comp", O_RDWR); ioctl (fd, FS_IOC_SETFLAGS, &flags) with FS_COMPR_FL added. Actual: -1 with EBADF. Expected: 0, as with O_RDONLY.
- Fix: Write fh = get_handle () instead of fh = NULL. (Tried.)
- Run: `./run fhandler-disk_file/setflags_compr.c`
- Printed:

		BUG: setting FS_COMPR_FL with O_RDONLY = 0, with O_RDWR = -1 (Bad file descriptor); expected 0 both times

## After rewinddir() or seekdir() in "/", readdir() returns wrong inode numbers

- Line 2367, medium, ran on Windows.
- Problem: When readdir() gets to mount points that have no real directory, such as /proc, readdir_helper() clears dirent_set_d_ino. rewinddir() and seekdir() keep that flag as it is. So from then on, d_ino of all files is a hash of the path instead of st_ino. This affects each directory that contains such mount points, such as / and /usr.
- Example: opendir ("/"), readdir() to the end, rewinddir(), readdir(): d_ino of etc is f344fbc91672454. Expected: 100000004e657, as the first time and as in st_ino. winsup/doc/highlights.xml promises that both are always the same.
- Fix: Remove the line that clears the flag: nothing reads it after that, except after rewinddir(). (Tried.)
- Run: `./run fhandler-disk_file/rewinddir_ino.c`
- Printed:

		BUG: d_ino of /etc is 100000004e657, and after rewinddir() f344fbc91672454; expected st_ino, 100000004e657, both times

## On FAT32, d_ino from readdir() is never equal to st_ino

- Line 2261, medium, ran on Windows. The list has it at winsup/cygwin/fhandler/process.cc:216, because [that file](../fhandler-process/bugs.md) has the same bug.
- Problem: File systems without usable inode numbers get a hash of the path instead. For d_ino, hash_path_name() (path.cc) converts the name with sys_mbstouni(), whose Length wrongly includes the terminating NUL, because sys_mbstowcs() counts it. So the hash covers one character more than the one for st_ino.
- Example: readdir() in a directory on a FAT32 disk, then lstat() of a file. Actual: d_ino is f233c300db779e65, and st_ino b0a6793bed41785b. Expected: the same, as winsup/doc/highlights.xml says.
- Fix: In sys_mbstouni() in winsup/cygwin/local_includes/wchar.h, subtract 1 from len if nms is -1. hash_path_name() is its only user. (Tried.)
- Run: `./run fhandler-disk_file/fat_ino.c`
- Printed:

		BUG: d_ino is f233c300db779e65, and st_ino b0a6793bed41785b; expected the same

## fstat() on an open file on NFSv4 returns the size and times of open()

- Line 217, medium, only read the code.
- Problem: fstat_by_nfs_ea() only asks for the current attributes if the file system is NFSv3. On NFSv4 it copies those that were stored when the file was opened. So st_size, st_mtime etc. don't change after write(), ftruncate(), or changes by others. Commit 3883fda70d1b added this condition; before it, the attributes were fetched for all NFS versions.
- Example: On an NFSv4 share: fd = open ("file", O_RDWR | O_APPEND); write (fd, buf, 100); fstat (fd, &st). Actual: st_size from before the write(). Expected: 100 more.
- Fix: Call pc.get_finfo (get_handle ()) for NFSv4, too, i.e. remove pc.fs_is_nfs3() from the condition.
- Printed:

		fstat_fs() calls only fstat_by_nfs_ea() for NFS, which reads from pc.nfsattr(). For an open descriptor, only pc.get_finfo() refreshes that, and its only call there is inside if (... && pc.fs_is_nfs3() && ...).

## fchmod() on an O_RDONLY descriptor fails on FAT32, and ignores the read-only attribute on NTFS

- Line 829, medium, ran on Windows.
- Problem: fchmod() changes the DOS attributes with the handle of the descriptor, which has no right for that if the file was opened with O_RDONLY. On FAT32, fchmod() then always fails. On NTFS, it returns 0, but a read-only attribute stays, so that the mode still has no write bits. Descriptors of directories are always opened with O_RDONLY.
- Example: fd = open (file, O_RDONLY) on FAT32; fchmod (fd, 0644) = -1 with EACCES, while chmod (file, 0644) = 0. On NTFS, with a file that has FILE_ATTRIBUTE_READONLY, fchmod (fd, 0644) = 0, but stat() says 0444 (fchmod_ro_attr.c).
- Fix: If get_access() has neither GENERIC_WRITE nor FILE_WRITE_ATTRIBUTES, open the file again by handle with FILE_WRITE_ATTRIBUTES for NtSetAttributesFile(), as fs_ioc_setflags() does.
- Run: `./run fhandler-disk_file/fat_fchmod.c`
- Printed:

		BUG: chmod() = 0, fchmod() of a descriptor opened with O_RDONLY = -1 (Permission denied); expected 0 both times

## fallocate (FALLOC_FL_ZERO_RANGE) doesn't extend a sparse file that ends in a hole

- Line 1385, medium, ran on Windows.
- Problem: In a hole, falloc_zero_range() writes only one zero byte at the start of each 64 KB block. If the end of the file is in that block, and the range goes beyond it, the file isn't extended, but fallocate() returns 0.
- Example: A sparse file of 1048676 bytes that ends in a hole; fallocate (fd, FALLOC_FL_ZERO_RANGE, 1048576, 50000) = 0. Actual: st_size stays 1048676. Expected: 1098576.
- Fix: Without FALLOC_FL_KEEP_SIZE, treat a block as data if off + chunk_len is beyond EndOfFile, so that all of it is written.
- Run: `./run fhandler-disk_file/zero_range_eof.c`
- Printed:

		BUG: fallocate() = 0, st_size = 1048676; expected 0 and 1098576

## With a cygdrive prefix such as /mnt/drives, readdir("/") returns the name "mnt/drives"

- Line 130, medium, ran on Windows. The list has it at winsup/cygwin/mount.cc:836, because [that file](../mount/bugs.md) has the same bug.
- Problem: readdir() adds the cygdrive prefix to the list of "/" without looking for a slash in it. So ls and find show a file name that contains a slash, even next to a real /mnt. pathnames.xml says that the prefix may be changed to another path. The name comes from mount_info::get_mounts_here() in mount.cc.
- Example: mount -c /mnt/drives; ls /. Actual: a file named mnt/drives. Expected: no such name; for /mnt itself, either mnt or nothing.
- Fix: In get_mounts_here() in winsup/cygwin/mount.cc, fill in cygd only if the prefix is directly below the directory, i.e. set its length to 0 if it contains another slash.
- Run: `./run fhandler-disk_file/cygdrive_slash.sh`
- Printed:

		BUG: ls / shows a file named 'mnt/drives'; expected 'mnt' or nothing

## facl (GETACLCNT) and acl (GETACLCNT) return a wrong number of entries

- Line 1060, medium, ran on Windows. The list has it at winsup/cygwin/sec/acl.cc:1240, because [that file](../sec-acl/bugs.md) has the same bug.
- Problem: For GETACLCNT, facl() calls getacl() without a buffer. get_posix_access() in sec/acl.cc only computes the number of entries if there is a buffer, and otherwise returns the index that it used last. So a program that allocates memory for that many entries gets an error from GETACL.
- Example: facl (fd, GETACLCNT, 0, NULL) = 2, but facl (fd, GETACL, 1000, acl) = 8. Expected: 8 both times.
- Fix: At the end of get_posix_access() in winsup/cygwin/sec/acl.cc, set pos to the number of used entries before the test of aclbufp, not inside it.
- Run: `./run fhandler-disk_file/facl_count.c`
- Printed:

		BUG: facl (GETACLCNT) = 2, but facl (GETACL) returns 8 entries; expected the same

## readdir() says DT_LNK for Unix domain sockets of Windows programs

- Line 180, low, ran on Windows.
- Problem: check_reparse_point_target() returns PATH_REP, a positive number, for a socket file that a Windows program made with AF_UNIX. readdir_check_reparse_point() takes each positive number for a symlink. lstat() says that it is a regular file, so programs that trust d_type and those that call lstat() disagree.
- Example: A Windows program binds an AF_UNIX socket to sockdir\win.sock; readdir() returns d_type 10 (DT_LNK), and lstat() S_IFREG. Expected: the same type, or DT_UNKNOWN.
- Fix: Only return true if the result is positive and contains PATH_SYMLINK.
- Run: `./run fhandler-disk_file/afunix_dtype.c`
- Printed:

		BUG: bind() = 0, d_type is 10, lstat() says S_IFMT 0100000; expected the same type, or DT_UNKNOWN (0)

## lseek() back to the start loses . and .. for posix_getdents() in a drive's root

- Line 2667, low, ran on Windows.
- Problem: Root directories of drives have no entries for . and .., so readdir() adds them once, and remembers that in flags. Only the functions rewinddir() and seekdir() in dir.cc reset these flags. posix_getdents_lseek() in syscalls.cc calls fhandler_disk_file::seekdir() directly, so they stay set, and the two entries are missing in the next round.
- Example: fd = open ("/cygdrive/c", O_RDONLY); posix_getdents() to the end; lseek (fd, 0, SEEK_SET); posix_getdents() to the end. Actual: no . and .. the second time. Expected: both again.
- Fix: Reset the flags (`dir->__flags` &= dirent_info_mask) in fhandler_disk_file::rewinddir(), which seekdir() calls, too.
- Run: `./run fhandler-disk_file/getdents_lseek.c`
- Printed:

		BUG: posix_getdents() returned 2 of '.' and '..', and after lseek (fd, 0, SEEK_SET) 0; expected the same

## ftruncate() to the current size doesn't update st_mtime

- Line 1208, low, ran on Windows.
- Problem: If the size doesn't change, falloc_allocate() does nothing. POSIX says that a successful ftruncate() updates the times of last modification and status change, and Linux does that.
- Example: A file of 3 bytes with an old st_mtime; ftruncate (fd, 3) = 0. Actual: st_mtime is unchanged. Expected: the current time.
- Fix: For `__FALLOC_FL_TRUNCATE` with an unchanged size, set the time, e.g. with utimens_fs() and UTIME_OMIT for the access time.
- Run: `./run fhandler-disk_file/ftruncate_mtime.c`
- Printed:

		BUG: ftruncate() to the same size = 0, st_mtime is 1000000000; expected the current time

## chattr +rc fails with EACCES and only sets the read-only flag

- Line 2767, low, ran on Windows.
- Problem: fs_ioc_setflags() sets the DOS attributes first. If the read-only attribute is among them, it can't open the file for writing afterwards, which it needs for changing the compression. So FS_IOC_SETFLAGS fails halfway.
- Example: touch x; chattr +rc x. Actual: Permission denied, and lsattr shows r but not c. Expected: both flags.
- Fix: If FS_READONLY_FL is new, set the DOS attributes after the compression and the encryption. If it gets removed, do it before, as now.
- Run: `./run fhandler-disk_file/chattr_rc.sh`
- Printed:

		BUG: chattr +rc x: 'chattr: Permission denied while trying to set flags on x', lsattr x: r--a----------; expected both flags

## fallocate() with an unsupported mode fails with EINVAL instead of EOPNOTSUPP

- Line 1428, low, ran on Windows.
- Problem: The caller accepts FALLOC_FL_COLLAPSE_RANGE, FALLOC_FL_INSERT_RANGE and FALLOC_FL_UNSHARE_RANGE, but fhandler_disk_file::fallocate() doesn't know them, and returns EINVAL. Linux returns EOPNOTSUPP for a mode that the file system doesn't support, and programs look for that before they do the work in another way.
- Example: fallocate (fd, FALLOC_FL_COLLAPSE_RANGE, 0, 65536) on a file of 1 MB. Actual: EINVAL. Expected: EOPNOTSUPP.
- Fix: Return EOPNOTSUPP at the end of fhandler_disk_file::fallocate().
- Run: `./run fhandler-disk_file/small_errors.c`
- Printed:

		BUG: fallocate (FALLOC_FL_COLLAPSE_RANGE) = -1 (Invalid argument); expected 0 or EOPNOTSUPP

## posix_fadvise() accepts a negative length

- Line 1103, low, ran on Windows.
- Problem: fadvise() only checks the advice. POSIX and Linux demand EINVAL if the length is negative.
- Example: posix_fadvise (fd, 0, -1, POSIX_FADV_NORMAL). Actual: 0. Expected: EINVAL (22).
- Fix: Also return EINVAL if length < 0.
- Run: `./run fhandler-disk_file/small_errors.c`
- Printed:

		BUG: posix_fadvise (fd, 0, -1, POSIX_FADV_NORMAL) = 0; expected EINVAL (22)

## st_dev of a FIFO isn't the device of its file system

- Line 499, low, ran on Windows.
- Problem: For FIFOs and device files on a disk, fstat_helper() sets not only st_rdev but also st_dev to the device number of the special file. POSIX says that st_dev is the device that contains the file, so the FIFO seems to be on another file system than its directory.
- Example: mkfifo ("fifo", 0600); lstat ("fifo", &st); lstat (".", &dir). Actual: st_dev is c4 for the FIFO and e44fbc2d for the directory. Expected: the same.
- Fix: Only set st_rdev in the two places (lines 499 and 518), and leave st_dev as get_dev() has set it.
- Run: `./run fhandler-disk_file/small_errors.c`
- Printed:

		BUG: st_dev of a FIFO is c4, and of its directory e44fbc2d; expected the same

## What else was checked

I read the whole file with its helpers and callers and ran nearly every operation on NTFS and FAT32; the fork hasn't changed this file, so all bugs are upstream's, and every program that also makes sense on Linux passes there (I didn't run pwrite_threads.c's FAT32 counterpart or the Cygwin-only ones there). Suspicions that turned out wrong: parallel pread() on a deleted file on NTFS, aio_read() followed by pread() in one thread, the limit of hard links, the block counts of sparse files, and handle leaks in normal and failing calls (about 50 operations, 200 times each). I could not test NFS, so the NFSv4 bug comes from reading only. Left out as limits of the design: readdir() cuts off names longer than 255 bytes in UTF-8, and telldir() counts entries, so positions shift if files are deleted meanwhile.
