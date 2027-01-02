# Files and paths

[Known bugs in winsup](../Known%20bugs%20in%20winsup.md) explains this list.

## winsup/cygwin/syscalls.cc

Programs: `work/syscalls/`

- 4646 (medium): openat(), fstatat() and the other `*at()` functions overflow a buffer with very long absolute paths. Fix: In the branch for absolute paths, fail with ENAMETOOLONG if strlen (pathname) >= NT_MAX_PATH, before copying. [atlong.c]
- 2331 (medium): rename() overflows a buffer with a very long path that ends in a slash. Fix: Fail with ENAMETOOLONG if olen or nlen is >= NT_MAX_PATH before copying, and do the same in mkdir() and rmdir(). Also in dir.cc. [renlong.c]
- 2487 (medium): rename() turns a .lnk symlink into a regular file. Fix: In local_includes/path.h, make is_lnk_special() return is_lnk_symlink () || (is_fs_special () && !issocket ()), as it was before commit 890086ad3704. With a changed DLL, this fixed both mv and ln -P. Also in fhandler/disk_file.cc. [lnkmove.sh]
- 3231 (medium): truncate() drops all fcntl() locks that the process has on the file. Fix: Don't use a descriptor: make an fhandler with build_fh_name(), open it for writing, call its fallocate (`__FALLOC_FL_TRUNCATE`, 0, length), and close it in a way that leaves the locks of the process alone. [trunclock.c]
- 3231 (medium): truncate() fails with EACCES if the file may be written but not read. Fix: Open the file with O_WRONLY instead of O_RDWR. [truncwo.c]
- 4667 (medium): fstatat() and fchownat() with AT_EMPTY_PATH use the old name instead of the descriptor. Fix: If the path is empty, AT_EMPTY_PATH is set and dirfd isn't AT_FDCWD, return fstat (dirfd, st) in fstatat() (tried with a changed DLL), and call the fhandler's fchown() in fchownat(). [emptypath.c]
- 4667 (medium): openat() and the other `*at()` functions use the wrong directory after it was renamed. Fix: In gen_full_path_at(), ask Windows for the current path of the directory's handle (GetFinalPathNameByHandleW()), and if it differs from the one in cfd->pc, convert it to a POSIX path and use that instead of cfd->get_name(). [dirfd.c]
- 4618 (medium): pclose() returns -1 and leaves a zombie if writing the rest fails. Fix: Remember the result of fclose(), call waitpid() in any case, and return the status. Return -1 only if fclose() failed and the status is 0. [pclose.c]
- 337 (medium): unlink() reports success but doesn't delete an open file with the attribute "temporary". Fix: Give try_to_bin() a parameter that only open() sets for O_TMPFILE, and test that in lines 337 and 498 instead of the attribute. [tempattr.c]
- 4936 (medium): Files made with O_TMPFILE and linkat() stay hidden and "temporary" for Windows. Fix: In winsup/cygwin/fhandler/base.cc, line 748, test for flags & (O_CREAT | O_TMPFILE) instead of flags & O_CREAT. With a changed DLL, the attributes were right then. Also reported for fhandler/disk_file.cc:823. [tmplink.c]
- 2407 (medium): rename() can't replace a FIFO or a device file, and fails with EROFS. Fix: Add && !newpc.is_fs_special () to the condition (tried with a changed DLL). Keep the error for message queues, because their files have no .lnk suffix, which line 2554 cuts off without looking. [renfifo.c]
- 2223 (medium): rename() crashes if the new name is the "exe" or "lnk" at the end of a longer string. Fix: Only compare the suffixes if len >= 4 (tried with a changed DLL). The comparisons in lines 2381 and 2428 need the same check. [renexe.c]
- 1771 (medium): isatty() doesn't set errno, which makes nohup write to the wrong file. Fix: Call set_errno (ENOTTY) in isatty() if is_tty() returns 0 (Tried.) [isatty.c]
- 3951 (medium): setpriority() reports success for a process or group that doesn't exist. Fix: Start with error = ESRCH, set it to 0 when the first process matches, and let later errors overwrite it. [setprio.c]
- 1488 (medium): open() with O_TMPFILE | O_EXCL fails if the directory is a symlink. Fix: Use PC_SYM_NOFOLLOW if O_NOFOLLOW is set, or if both O_CREAT and O_EXCL are set, instead of for O_EXCL alone. [otmpsym.c]
- 3370 (low): setpgid() accepts groups that don't exist, and lets session leaders leave their group. Fix: Fail with EPERM if p->sid == p->pid, or if pgid != pid and no process with this pgid and the same sid exists (look with winpids, as setpriority() does). [setpgid.c]
- 1567 (low): open() loses a descriptor number if a signal handler or cancellation ends it while it waits. Fix: For FIFOs, don't reserve a number before open_with_arch(). Look for a free one afterwards, and close the FIFO again if there is none. [openjmp.c]
- 4915 (low): linkat() with AT_EMPTY_PATH can link the wrong file if another thread closes the descriptor. Fix: Make newpath first, and call and return cfd->link (newpath) inside the block where cfd exists. Only shown with a changed DLL. [linkrace.c]
- 1030 (low): rmdir() leaks a handle if the directory only holds files that wait for deletion. Fix: Only set fh to NULL if NtOpenFile() really failed: add !NT_SUCCESS (status2) to the condition in line 1027, and don't enter the last branch with success either. [rmdirleak.c]
- 4603 (low): pclose() crashes if the descriptor of the stream is already closed. Fix: Get the fhandler with cygheap_fdget in an inner block, and return -1 (EBADF) if it is < 0. The block must end before fclose(), so that no reference is left. [pclosefd.c]
- 2887 (low): system() returns 127 instead of exit status 127 if /bin/sh can't be started. Fix: Set res to 127 << 8. [sysnosh.c]
- 4303 (low): getutxid(), getutxline() and pututxline() write into their const argument. Fix: Copy the argument into a local struct utmpx, set ut_time there, and pass the copy on. pututxline() then has to return the copied data, as it already does with utx. [utxconst.c]
- 3449 (low): mkfifo() and mknod() set a wrong errno or none if the name is too long. Fix: Call set_errno (ENAMETOOLONG) before leaving in line 3450, and check w32path.error before w32path.exists (). [mkfifolong.c]
- 2948 (low): pathconf() reports ENOENT for every invalid path. Fix: Before the check of fh->exists (), call set_errno (fh->error ()) if fh->error () is set, as statvfs() does. [pathconf.c]
- 5004 (low): readlinkat() treats any path as empty if the descriptor isn't a directory. Fix: Only go on after the error if `*pathname` is '\0', and leave with the errno of gen_full_path_at() otherwise. [readlinkat.c]
- 4873 (low): futimesat() with a NULL path fails with ENOTDIR for everything but directories. Fix: In futimesat(), return futimes (dirfd, times) if pathname is NULL and dirfd isn't AT_FDCWD. [futimesat.c]
- 5208 (low): tmpfile() fails if TMPDIR names a directory that doesn't exist. Fix: If open() fails with the directory from TMPDIR, try again with P_tmpdir. [tmpdir.c]
- 1534 (low): open() with O_TMPFILE, and so tmpfile(), leaks the name of the file. Fix: Call free (new_path) right after build_fh_name(), before looking at its result (keep errno). [tmpleak.c]
- 1254 (low): strace shows the argument of getsid() as its result, and garbage as its argument. Fix: Pass res before pid. [getsid.sh]
- Listed elsewhere: 1447 (fhandler/disk_file.cc:1974, pwrite_negative.c), 2024 (fhandler/base.cc:1896, fsync_rdonly.c).

## winsup/cygwin/path.cc

Programs: `work/path/`

- 4295 (medium): cygwin_conv_path_list (CCP_POSIX_TO_WIN_W) ignores the buffer size and overflows the buffer. Fix: Keep the caller's size in a variable of its own, compare it with the length of the result, and return ENOSPC if it is too small. For size 0, convert the list and return the real length instead of an estimate. [conv_list_overflow.c]
- 3360 (medium): stat() reports an inaccessible file as a directory, with uninitialized times and sizes. Fix: Swap the two branches of "if (basename.Length)", as the comment above it says: set the error if there is a basename, and FILE_ATTRIBUTE_DIRECTORY otherwise. [inaccessible.c]
- 1706 (medium): One bad element in $PATH cuts off the rest of %PATH% for Windows programs. Fix: Skip an element that can't be converted, or copy it unchanged, and go on. If the function has to fail, return get_errno() instead of -1. [path_trunc.sh]
- 3450 (medium): A symlink named bar.lnk is also found as 'bar', so rm bar deletes it. Fix: Before the check for reparse points, treat the file as not found if suffix.lnk_match () and ext_tacked_on () are true and it is a reparse point, as the later branch does for other files. [lnkname.sh]
- 2105 (medium): mkfifo foo and mknod foo overwrite an existing file foo.lnk. Fix: Only allow an existing file if win32_newpath existed already before .lnk was appended. Otherwise fail with EEXIST. [mkfifo_lnk.sh]
- 5002 (medium): chdir() hangs forever after getcwd() failed because of an invalid pointer. Fix: Copy the path into a buffer of tmp_pathbuf while holding the lock, and only copy it to the caller's buffer after release_read (). [getcwd_efault.c]
- 855 (medium): Symlinks below /proc/self/fd/N aren't found, depending on the length of the names. Fix: After the copy, set tail = path_end = strchr (path_copy, '\0') before going to retry_fs_via_processfd. Also reported for fhandler/process.cc:426. [procfd_link.c]
- 1852 (medium): symlink() to nodir/../foo fails with EFAULT with winsymlinks:lnk, native or nativestrict. Fix: In symlink_native(), do the check whether the target exists right after resolve_symlink_target(). For shortcuts, leave out the ID list and use oldpath as the relative path if win32_oldpath.get_win32 () is NULL. [symlink_efault.sh]
- 2696 (medium): With the cygdrive prefix /, a symlink to /mnt can't be read or deleted (EIO). Fix: Don't replace /mnt and /mnt/ if mount_table->cygdrive_len is 1, like symlink_wsl(). [mnt_eio.sh]
- 1940 (medium): Native symlink to a symlink to a directory lacks the directory flag, so Windows can't follow it. Fix: If win32_oldpath is a symlink, check its path once more with PC_SYM_FOLLOW, and set SYMBOLIC_LINK_FLAG_DIRECTORY if that is a directory. [linklink.sh]
- 2869 (medium): Target of a native symlink like \Windows depends on the drive of the working directory. Fix: Give posixify() the native path of the symlink, and take the drive or `\\server\share` from that instead of cwd.get_drive (). [rootrel.sh]
- 3103 (medium): On a subst drive, files behind a symlink to a similarly named directory aren't found. Fix: In both branches, return false unless the character behind the prefix in fpath is a backslash or the terminating NUL. [subst.sh]
- 4149 (medium): realpath() of an unsupported `\\?\` path returns the path of an unrelated file. Fix: Check the return value of conv_to_posix_path(), and if it isn't 0, set errno to it and return NULL. [small.c]
- 4170 (medium): realpath() writes more than PATH_MAX bytes into the caller's buffer. Fix: If resolved isn't NULL and the path has PATH_MAX or more characters, fail with ENAMETOOLONG. [deep_cwd.c]
- 5001 (medium): getcwd (NULL, size) allocates only the length of the path, not size bytes. Fix: In cwdstuff::get(), allocate ulen bytes if the caller gave a size, and strlen + 1 only if it was 0. [small.c]
- 3893 (medium): fchdir() goes to the wrong directory if the opened one was renamed. Fix: Get the present path from the descriptor's handle with GetFinalPathNameByHandleW (), and if it isn't the one that the name leads to, go to that. [fchdir_rename.c]
- 372 (medium): //server/share/link/.. gives // instead of / if link points to a directory like /tmp. Fix: After the stpcpy() of head.get_posix (), set dst_start anew: to dst + 1 if dst begins with two slashes, otherwise to dst. [small.c]
- 355 (low): 16 nested symlinks with ".." in their targets end the process with api_fatal(). Fix: Call tp.check_usage (6, 4) instead of (4, 3). [nested.c]
- 1718 (low): cygwin_conv_path_list() writes one byte behind the buffer and returns a length as errno. Fix: Before each conversion, leave the loop with ENOSPC if no space is left, and write the NUL byte over the last delimiter in that case. [conv_list_overflow.c]
- 4055 (low): cygwin_conv_path (CCP_WIN_A_TO_POSIX) fails with errno 0. Fix: Write set_errno (error) instead of set_errno (p.error). [small.c]
- 440 (low): cygpath -w x:y prints X:y, a path on drive X:, for the file x:y. Fix: Let mkrelpath() leave the path absolute if what remains begins with a letter and a colon. [small.c]
- 1537 (low): In a UNC working directory, \dir is looked up on a wrong share or server. Fix: In cwdstuff::set(), test win32.Buffer[0] == `L'\\'` instead of eoBuffer[0]. In normalize_win32_path(), drop the --tail. [unc_init.c]
- 361 (low): A symlink loop before ".." gives ENOTDIR instead of ELOOP. Fix: Return head.error if it isn't 0, before the checks of exists () and isdir (). [small.c]
- 1997 (low): symlink() fails with EFAULT if a short target string ends right before unmapped memory. Fix: In path_prefix_p(), compare the first len1 characters before looking at path2[len1]. [small.c]
- 2528 (low): Old-style symlink file without a final NUL byte gets a target with random characters. Fix: Read at most NT_MAX_PATH - sizeof (WCHAR) bytes, and always write a terminating L'\0' behind them, not only for Interix symlinks. [sysfile.c]
- 1584 (low): DOS paths `C:\d\x:y\..\z` and C:.\d are normalized wrongly. Fix: Drop the condition tail[-2] != ':'. In the branch for "./", test tail[-1] == `'\\'`, as the one for ".." does, instead of src[-1]. [small.c]
- 4303 (low): cygwin_conv_path_list (..., NULL, 0) leaks memory, and reads behind an empty string. Fix: Free winp before returning the size. In conv_path_list_buf_size(), only advance p if `*p` isn't NUL. [small.c]
- 5020 (low): basename ("///") returns // instead of /. Fix: Use strspn (path, `"/\\")` == 2 instead of > 1, as in dirname(). [small.c]
- 3730 (low): readlink() with a buffer size of 0 returns 0 instead of failing with EINVAL. Fix: Replace the check buflen < 0 by one that fails with EINVAL if buflen is 0. [small.c]

## winsup/cygwin/mount.cc

Programs: `work/mount/`

- 1785 (high): mount() copies paths of 260 bytes or more into arrays of 260 bytes. Fix: In add_item(), normalize the POSIX path into a tmp_pathbuf buffer, too, and return ENAMETOOLONG if one of the two results doesn't fit into CYG_MAX_PATH. Check the length of the cygdrive prefix in write_cygdrive_info() and from_fstab_line(), too. [mountlong.c]
- 1024 (high): conv_to_posix_path() turns the Windows path of the root directory plus backslash into "//". Fix: Only append the slash if the mount point isn't the root: if (addslash || (!nextchar && append_slash && mi.posix_pathlen > 1)). (Tried.) [rootslash.c]
- 1210 (medium): A line with less than 4 fields in /etc/fstab makes Cygwin ignore later lines. Fix: Remember before writing the NUL whether `*cend` was already the end of the line, and if so, continue at cend instead of cend + 1, for each field. (Tried.) Also in utils/path.cc. [fstabline.sh]
- 283 (medium): fs_info cache takes a local volume for a remote one, and vice versa. Fix: Call NtQueryVolumeInformationFile() with FileFsDeviceInformation before fsi_cache.search(), and make FILE_REMOTE_DEVICE part of the hash. [remcache.c]
- 395 (medium): fs_info::update() takes NTFS shares of Windows 11 for "cifs" and renames files. Fix: Remove FILE_CASE_SENSITIVE_SEARCH from MINIMAL_WIN_NTFS_FLAGS. (Tried.) [cifs.c]
- 581 (medium): After seteuid(), the new user's mount table can lack /usr/bin and /usr/lib. Fix: Set got_usr_bin and got_usr_lib to false in mount_info::init() if user_init is false, before create_root_entry(). (Tried.) [usrbin.sh]
- 1839 (medium): mount() with MOUNT_BIND binds the wrong directory for ".." or double slashes. Fix: Call normalize_posix_path() for the source before conv_to_win32_path(), in mount() and in from_fstab_line(), and return its error. [bindnorm.c]
- 1247 (medium): Bind mounts in /etc/fstab get "user", "noumount" and "auto" from their source. Fix: Keep the line's own flags, and only add those of the source without MOUNT_SYSTEM, MOUNT_CYGDRIVE, MOUNT_IMMUTABLE and MOUNT_AUTOMATIC. Do the same in mount(). Tried out for fstab, it works. Also reported for utils/mount.cc:432. [bindflags.sh]
- 1947 (medium): Nested getmntent() loops share one position, so the outer loop never ends. Fix: Let setmntent() allocate a small struct with the position and the drive mappings, return it as the FILE `*`, use it in getmntent() and getmntent_r(), and free it in endmntent(). [mntnest.c]
- 939 (medium): cygwin_conv_path() writes into the constant Windows path that it converts. Fix: Convert src_path to the multibyte buffer first, and strip the prefix there, only if `"UNC\"` or a drive letter follows. The other function already returns EINVAL for the rest. [convconst.c]
- 836 (medium): With a cygdrive prefix like /mnt/drives, readdir("/") returns the name "mnt/drives". Fix: In get_mounts_here(), only return the last component of the prefix, and only if the rest of it is parent_dir; otherwise, return an empty string. To show it in other directories than the root, fhandler/disk_file.cc must also drop its checks for parent_dir_len == 1. Also reported for fhandler/disk_file.cc:130. [prefixdir.c]
- 1899 (medium): get_device_type() takes some subst drives for floppies and hides them. Fix: #define is_dev(d,s) (!wcsncmp ((d), (s), sizeof (s) / sizeof (WCHAR) - 1)). (Tried.) [subst.c]
- 2185 (medium): fixup_if_match() takes \Device\HarddiskVolume31 for \Device\HarddiskVolume3. Fix: Also require that path[m->ntlen] is a backslash or NUL. (Tried.) [drivemap.c]
- 1657 (medium): getmntent() overflows thread-local memory if a volume is mounted in a long folder. Fix: Make the two buffers in cygtls.h pointers to malloced memory of the right size, or at least skip entries in cygdrive_getmntent() that don't fit. [volmnt.c]
- 1842 (low): mount() with MOUNT_BIND returns 1 without errno if the source can't be converted. Fix: Call set_errno (error ?: ENAMETOOLONG) and return -1. [bindret.c]
- 1445 (low): Processes change and read the shared mount table without a lock. Fix: Take a lock in the user's shared memory in add_item(), del_item() and write_cygdrive_info(). For readers, sort into local arrays and use a sequence counter, so that they try again if the table has changed. [mountlost.c]
- 590 (low): With 62 or more mounts in /etc/fstab, /usr/lib and /usr/bin silently aren't mounted. Fix: Add the automatic /usr/bin and /usr/lib before reading /etc/fstab; lines for them replace these entries, as they have MOUNT_SYSTEM and aren't immutable. Print a message if the table is full. [full.sh]
- 832 (low): readdir() shows mount points of a directory whose name differs in case. Fix: Use strncmp(), and strncasematch() only if mi->flags has MOUNT_NOPOSIX. [casedir.c]
- 1585 (low): umount() and cygwin_conv_path() overflow path buffers with paths of about 32768 bytes. Fix: Return ENAMETOOLONG in del_item() if strlen (path) >= NT_MAX_PATH, and in conv_to_posix_path() if the prefix plus the path doesn't fit, before calling cygdrive_posix_path(). [umountlong.c]

## winsup/cygwin/fhandler/base.cc

Programs: `work/fhandler-base/`

- 200 (high): read() and write() of 4 GB or more: only the low 32 bits of the length count. Fix: Limit len to 0x7ffff000, as Linux does, at the beginning of raw_read() and raw_write(), and in pread() and pwrite() of disk_file.cc. Tried for read() with a changed DLL: it works. Also in fhandler/disk_file.cc, fhandler/pipe.cc. [read_4g.c]
- 1120 (medium): writev() of 2 to 4 GB writes behind its buffer and fails with EFAULT. Fix: Make nbytes in writev() and frag in readv() and writev() ssize_t. (Tried.) [writev_2g.c]
- 324 (medium): open(O_RDONLY | O_APPEND) checks write permission instead of read permission on FIFOs. Fix: Derive the mode from flags & O_ACCMODE alone: R_OK | W_OK for O_RDWR, W_OK for O_WRONLY, else R_OK. (Tried.) [fifo_append.c]
- 379 (medium): open() and access() of FIFOs and device files ignore supplementary groups. Fix: In the three group comparisons of fhaccess(), also accept the group if CheckTokenMembership() says so for its SID, as sec/acl.cc does. Tried with a changed DLL: it works. Calling check_file_access() instead would be wrong, because the ACL of a FIFO doesn't reflect its mode. [fifo_group.c]
- 1896 (medium): fsync() and fdatasync() fail with EACCES on a descriptor opened read-only. Fix: On ERROR_ACCESS_DENIED with an O_RDONLY descriptor, open the file again by its handle (pc.init_reopen_attr()) with FILE_WRITE_DATA | SYNCHRONIZE and flush that. If this isn't permitted, keep the error, because nothing was flushed. (Tried.) Also reported for syscalls.cc:2024. [fsync_rdonly.c]
- 1288 (medium): pread() and pwrite() fail with ESPIPE on /proc files, disks and /dev/zero. Fix: Let the base functions do what fhandler_disk_file does in text mode: remember the position, lseek(), read() or write(), and lseek() back. If lseek() fails, they fail with its ESPIPE. Also reported for fhandler/virtual.cc:179. [pread_devices.c]
- 1508 (medium): F_SETFL can't switch O_DIRECT, but returns success, so dd oflag=direct fails. Fix: Accept O_DIRECT in F_SETFL for disk files: if it changes, open the file again by its handle with or without FILE_NO_INTERMEDIATE_BUFFERING, copy the file position, and replace the handle. [setfl_direct.c]
- 269 (medium): write() from untouched MAP_NORESERVE memory fails with EACCES or EFAULT. Fix: In raw_write(), on STATUS_ACCESS_VIOLATION or STATUS_INVALID_USER_BUFFER, call mmap_is_attached_or_noreserve(), and try once more if it returns MMAP_NORESERVE_COMMITED. This works for files with a changed DLL; pwrite() in disk_file.cc and raw_write() in pipe.cc need the same. Also in fhandler/disk_file.cc, fhandler/pipe.cc. [write_noreserve.c]
- 1016 (medium): write() in text mode returns -1 although it has written a part of the data. Fix: Return -1 only if res is still 0, and otherwise the number of bytes that the complete pieces contained. (Tried.) [text_partial.c]
- 913 (medium): read() in text mode loses a final '\r', or invents a byte after it. Fix: Write `"if ((ssize_t) c1len <= 0) *dst++ = *src;"`, so that the '\r' is returned if nothing follows it. (Tried.) [text_cr.c]
- 1510 (medium): fcntl(F_SETFL) has no effect on duplicates of the descriptor. Fix: There is no small fix: O_APPEND and O_NONBLOCK would have to be in memory that all descriptors and processes of an open file share. As a start, F_SETFL could also set them in the descriptors of its own process that have the same unique_id. [setfl_dup.c]
- 1499 (medium): fcntl(F_GETFL) also returns O_CREAT, O_TRUNC, O_EXCL, O_NOCTTY and O_CLOEXEC. Fix: Return get_flags () & ~(O_CREAT | O_EXCL | O_TRUNC | O_NOCTTY | O_CLOEXEC) for F_GETFL. (Tried.) [getfl_flags.c]
- 275 (low): write() of an invalid pointer to a file fails with EACCES, not EFAULT. Fix: In winsup/cygwin/local_includes/errmap.h, line 1793, map 1784 (ERROR_INVALID_USER_BUFFER) to EFAULT. (Tried.) Also in fhandler/disk_file.cc. [write_efault.c]
- 977 (low): write() of 2 GB or more in text mode returns 0 and writes nothing. Fix: Make left_in_data ssize_t. (Tried.) [text_2g.c]
- 919 (low): read() in text mode mishandles the byte it read ahead after a '\r'. Fix: If the file can be seeked, move its position back by one byte instead of keeping the byte. Otherwise, put the kept byte at the start of the buffer, read the rest behind it, and then convert all of it. [text_lookahead.c]
- 1056 (low): readv() leaks its buffer if a handler calls siglongjmp() or the thread is cancelled. Fix: Keep the buffer in the thread's `_my_tls.locals`, so that the next readv() or writev() of the thread, or its end, can free one that was left behind. [readv_cancel.c]
- 1858 (low): posix_fadvise() returns -1 instead of an error number for devices. Fix: Return 0 for a valid advice, as Linux does for devices, and EINVAL for an invalid one, without touching errno. [fadvise_errno.c]
- 1881 (low): futimens() and utimensat() fail with EINVAL on pipes, terminals and /dev/null. Fix: Return 0 instead of EINVAL, as fchmod() and fchown() of fhandler_base do. [futimens_dev.c]
- Listed elsewhere: 1519 (flock.cc:960, constant.c), 1320 (flock.cc:409, tty.c).

## winsup/cygwin/fhandler/disk_file.cc

Programs: `work/fhandler-disk_file/`

- 1707 (high): After exec(), pread(), pwrite() and close() of an inherited descriptor use a wrong handle. Fix: Add fhandler_disk_file::fixup_after_exec(), which sets prw_handle to NULL and calls fhandler_base::fixup_after_exec(). Tried with a changed DLL: it works. (exec_close.c shows the wrong close(), but not in every run.) [exec_pread.c]
- 1786 (high): pread() returns garbage on a stdin that a Windows program redirected from a file. Fix: In prw_open(), set FILE_SYNCHRONOUS_IO_NONALERT (and SYNCHRONIZE in the access mask) whenever aio is NULL, instead of relying on get_options(). The NtOpenFile() in falloc_zero_range() needs the same. Tried for pread() with a changed DLL: it works. [stdin_pread.c]
- 1328 (high): posix_fallocate() overwrites data of a sparse file opened with O_WRONLY. Fix: Open zo_handle first, with FILE_READ_DATA too, query the ranges with it, and return the error if the query fails. [fallocate_wronly.c]
- 1326 (high): posix_fallocate() overwrites data of sparse files with more than 4096 data ranges. Fix: On STATUS_BUFFER_OVERFLOW, query again from the end of the last returned range once the loop gets there. [fallocate_ranges.c]
- 1973 (high): Parallel pread() or pwrite() mix up offsets if the file can't be opened again. Fix: Open prw_handle already in open() when reopening will be impossible later, as the comment above prw_open() suggests. At least put a lock around the fallback, which still leaves read() and write() of other threads unprotected. Also reported for aio.cc:493. [pwrite_threads.c]
- 1786 (medium): pread() in a child or on a duplicate deletes an O_TMPFILE file. Fix: Use get_options () & ~FILE_DELETE_ON_CLOSE in prw_open() and falloc_zero_range(). (Tried.) [tmpfile_dup.c]
- 1849 (medium): Two threads calling the first pread() leak a handle that keeps the file open. Fix: Let prw_open() open into a local variable and store it with InterlockedCompareExchangePointer(), and close its own handle if another thread was first. [pread_leak.c]
- 1847 (medium): pread() fails with EBADF while another thread uses aio_read() on the descriptor. Fix: Keep two handles, one for synchronous and one for asynchronous calls, and close them only in close(). Also reported for aio.cc:284. [aio_pread.c]
- 1974 (medium): pwrite() with a negative offset appends to the file, or returns a wrong count. Fix: Return -1 with EINVAL at the start of pread() and pwrite() if offset < 0. Also reported for syscalls.cc:1447. [pwrite_negative.c]
- 1851 (medium): pread() and pwrite() of 4 GB or more transfer the wrong length, or nothing. Fix: Limit count to 0x7ffff000, as Linux does, before both calls. Also in fhandler/base.cc. [pread_4g.c]
- 1864 (medium): pread() returns 0 instead of data for new MAP_NORESERVE memory. Fix: Instead of calling is_at_eof (prw_handle), compare offset with the EndOfFile of the file. [pread_noreserve.c]
- 1801 (medium): pwrite() after pread() fails with EACCES on a file created read-only. Fix: If NtReadFile() or NtWriteFile() fails with STATUS_ACCESS_DENIED, go to non_atomic. The update of the comment above prw_open() belongs to it. [pread_pwrite_ro.c]
- 1616 (medium): write() after futimens() on the same descriptor doesn't update st_mtime. Fix: After success, call NtSetInformationFile() once more with -2 for each time that was set, which makes Windows update it again. (Tried.) [futimens_write.c]
- 2863 (medium): FS_IOC_SETFLAGS with FS_ENCRYPT_FL loses the file position and the inheritance. Fix: Save the position with lseek (0, SEEK_CUR) before closing and restore it afterwards, and call set_no_inheritance() with close_on_exec() for the new handle. [setflags_encrypt.c]
- 2811 (medium): FS_IOC_SETFLAGS with FS_COMPR_FL fails with EBADF on an O_RDWR descriptor. Fix: Write fh = get_handle () instead of fh = NULL. (Tried.) [setflags_compr.c]
- 2367 (medium): After rewinddir() or seekdir() in "/", readdir() returns wrong inode numbers. Fix: Remove the line that clears the flag: nothing reads it after that, except after rewinddir(). (Tried.) [rewinddir_ino.c]
- 217 (medium): fstat() on an open file on NFSv4 returns the size and times of open(). Fix: Call pc.get_finfo (get_handle ()) for NFSv4, too, i.e. remove pc.fs_is_nfs3() from the condition. Only read.
- 829 (medium): fchmod() on an O_RDONLY descriptor fails on FAT32, and ignores the read-only attribute on NTFS. Fix: If get_access() has neither GENERIC_WRITE nor FILE_WRITE_ATTRIBUTES, open the file again by handle with FILE_WRITE_ATTRIBUTES for NtSetAttributesFile(), as fs_ioc_setflags() does. [fat_fchmod.c]
- 1385 (medium): fallocate (FALLOC_FL_ZERO_RANGE) doesn't extend a sparse file that ends in a hole. Fix: Without FALLOC_FL_KEEP_SIZE, treat a block as data if off + chunk_len is beyond EndOfFile, so that all of it is written. [zero_range_eof.c]
- 180 (low): readdir() says DT_LNK for Unix domain sockets of Windows programs. Fix: Only return true if the result is positive and contains PATH_SYMLINK. [afunix_dtype.c]
- 2667 (low): lseek() back to the start loses . and .. for posix_getdents() in a drive's root. Fix: Reset the flags (`dir->__flags` &= dirent_info_mask) in fhandler_disk_file::rewinddir(), which seekdir() calls, too. [getdents_lseek.c]
- 1208 (low): ftruncate() to the current size doesn't update st_mtime. Fix: For `__FALLOC_FL_TRUNCATE` with an unchanged size, set the time, e.g. with utimens_fs() and UTIME_OMIT for the access time. [ftruncate_mtime.c]
- 2767 (low): chattr +rc fails with EACCES and only sets the read-only flag. Fix: If FS_READONLY_FL is new, set the DOS attributes after the compression and the encryption. If it gets removed, do it before, as now. Also reported for utils/chattr.c:161. [chattr_rc.sh]
- 1428 (low): fallocate() with an unsupported mode fails with EINVAL instead of EOPNOTSUPP. Fix: Return EOPNOTSUPP at the end of fhandler_disk_file::fallocate(). [small_errors.c]
- 1103 (low): posix_fadvise() accepts a negative length. Fix: Also return EINVAL if length < 0. [small_errors.c]
- 499 (low): st_dev of a FIFO isn't the device of its file system. Fix: Only set st_rdev in the two places (lines 499 and 518), and leave st_dev as get_dev() has set it. [small_errors.c]
- Listed elsewhere: 823 (syscalls.cc:4936, tmplink.c), 2261 (fhandler/process.cc:216, d_ino.c), 130 (mount.cc:836, prefixdir.c), 1060 (sec/acl.cc:1240, aclcount.c).

## winsup/cygwin/fhandler/pipe.cc

Programs: `work/fhandler-pipe/`

- 634 (high): write() interrupted by a signal reports fewer bytes than the reader received. Fix: In blocking mode, too, never start a write that may have to be cancelled: write only what fits (pipe_data_available(PDA_WRITE)), and wait for space with cygwait(select_sem, 1) in a loop, as raw_read() does. Tried with a changed DLL: it also cures write_longjmp, write_eintr and native_kill below, and 300 MB through a pipe took about as long as before, with a Cygwin and with a Windows reader. [write_count.c]
- 318 (high): read()/write() on a pipe fail with EACCES, then others hang, after a user of it died. Fix: Handle WAIT_ABANDONED_0 like WAIT_OBJECT_0 in both switch statements (tried with a changed DLL: cures all cases), and release pipe_mtx before static_cancel_self() in line 362. [abandoned.c]
- 119 (medium): /dev/stdin, /dev/stdout, /dev/stderr and /dev/fd/N can't be opened if a Windows program made the pipes. Fix: In fhandler_pipe::init(), if uniq_id is 0, make one (NtAllocateLocallyUniqueId(), shifted left by 1, as bit 0 means the writing end), and call pc.set_posix ("pipe:[ID]") as pipe_worker() does. (Tried.) [native_names.c]
- 604 (medium): Leaving write() on a full pipe with siglongjmp() corrupts the stack later. Fix: Have no write pending while signal handlers can run, by the same fix as for line 634 (tried: cures the corruption). Also release pipe_mtx while waiting, so that it doesn't stay locked. [write_longjmp.c]
- 360 (medium): read() keeps the pipe locked if its signal handler calls longjmp() or the process is stopped. Fix: Release pipe_mtx before cygwait (select_sem, ...) in the loop, and take it again afterwards with cygwait (pipe_mtx, INFINITE). Tried with a changed DLL: cures both cases. [read_longjmp.c]
- 606 (medium): A signal never interrupts write() to a full FIFO. Fix: Write (!pipe_mtx || WAIT_OBJECT_0 == cygwait (pipe_mtx, (DWORD) 0)) in the condition. (Tried.) [fifo_eintr.c]
- 626 (medium): A signal doesn't interrupt write() on a pipe while a slow reader reads. Fix: The fix for line 634 removes this loop for pipes, so that a signal ends the wait at once (tried: write() returned 0.000 s after the signal). [write_eintr.c]
- 596 (medium): Nothing, not even SIGKILL, ends a program that waits in write() on a Windows program's pipe. Fix: Only write what fits into the pipe, and wait for space in a loop that handles signals, as for line 634. Tried with a changed DLL: SIGINT ends yes at once. [native_kill.c]
- 635 (medium): A nonblocking write() waits for the reader if another process writes a lot. Fix: Only call ReleaseMutex() in line 635 if the cygwait() in line 606 has taken the mutex a second time. Tried with a changed DLL: no slow write in 40 s, before that 9 to 16 in 20 s. [nonblock_waits.c]
- 327 (medium): read() and nonblocking write() on a pipe go wrong with lengths of 4 GiB. Fix: Limit len1 to 0x7ffff000 before the cast, in both functions, as Linux limits each read() and write(). [write_4gib.c]
- 189 (medium): read() hangs on another process's pipe opened through /proc/PID/fd/N. Fix: After init() in open(), duplicate fh->select_sem from the other process, if it has one, and call open_setup (flags), which creates pipe_mtx. (Tried.) [other_process.c]
- 96 (medium): The writing end of another process's pipe can't be opened through /proc/PID/fd/N. Fix: Test a & GENERIC_WRITE in init() (tried with a changed DLL: works), and free both fhr and fhw with cfree() on all paths of open() (now free() is used for memory of the cygheap in line 198). [other_process.c]
- 133 (medium): A pipe opened through /dev/stdin or /dev/fd/N can't be opened that way again. Fix: In open_with_arch(), don't call set_unique_id() for pipes: if (!nohandle () && !ispipe ()). Tried with a changed DLL: both the program and the shell command work. [reopen_twice.c]
- 142 (medium): open() of a pipe through /dev/stdin or /proc/self/fd/N ignores O_NONBLOCK. Fix: Call set_nonblocking (flags & O_NONBLOCK) after copy_from() and after init() in open(). (Tried.) [reopen_nonblock.c]
- 1172 (medium): ioctl (FIONREAD) fails with EPIPE at the end of a pipe. Fix: If PeekNamedPipe() fails with ERROR_BROKEN_PIPE, set n to 0 and return success. [fionread.c]

## winsup/cygwin/dtable.cc

Programs: `work/dtable/`

- 460 (high): Writing to stdout fails with EBADF if a Windows program opened it for appending. Fix: If the handle isn't a pipe and has FILE_APPEND_DATA but not FILE_WRITE_DATA, treat it as writable (GENERIC_WRITE, O_WRONLY), and set O_APPEND after init(). (Tried.) [append.c]
- 178 (medium): close (0) also closes stdout if a Windows program passed one handle for both. Fix: In stdio_init(), also duplicate the handles of stdout and stderr if they equal that of stdin, as the code already does for stdout == stderr. (Tried.) [samehandle.c]
- 381 (medium): read() from a socket that a Windows program passes as stdin fails with EINVAL. Fix: For a socket, call set_socket_handle() instead of init(), with the family from getsockname() and the type from SO_TYPE. (Tried.) [sockstdin.c]
- 482 (medium): Locks on a file that a Windows program passes as stdin exclude nobody. Fix: After init() of a disk file, call pc.get_finfo (handle), set ino from pc.get_ino () as fhandler_disk_file::open() does, and call set_unique_id (). Tried with a changed DLL: both kinds of locks work. [stdlock.c]
- 979 (medium): A child can never use a descriptor that another thread was opening during fork(). Fix: In the loops of fixup_after_fork() and fixup_after_exec(), call fds.unreserve (i) for each slot that has no fhandler. (Tried.) [reserved.c]
- 984 (medium): fork() fails while a descriptor of a FIFO is open that was opened with O_PATH. Fix: In fhandler_fifo::fixup_after_fork() and fixup_after_exec() in fhandler/fifo.cc, return right after calling the function of fhandler_base if nohandle () or O_PATH is set, as fhandler_fifo::fcntl() already checks. [fifopath.c]
- 520 (medium): fstat (0) crashes if a Windows program passes a file whose name is over 255 bytes. Fix: Call fh->set_name (name) in the error case of build_fh_name(). With a changed DLL, that stopped the crash. For right results of fstat (), init_std_file_from_handle() should use an fhandler_disk_file if the handle is a disk file. [longname.c]
- 1126 (medium): stdin and stdout on network drives get a wrong name that doesn't exist. Fix: Treat the prefix \Device\Mup\ like the other two: replace it with `\\` to get `\\SERVER\SHARE\`... Tried with a changed DLL: it works for a share; a mapped drive then gets the name of its share. [unc.c]
- 929 (medium): Starting a Windows program moves the position of O_APPEND files with O_CLOEXEC, too. Fix: Skip descriptors with close_on_exec () in set_file_pointers_for_exec(). (Tried.) [appendpos.c]
- 321 (medium): cygwin_attach_handle_to_fd() writes outside of the descriptor table. Fix: Return -1 if fd is negative after find_unused_handle(), or not below OPEN_MAX. If it is not below size, call find_unused_handle (fd) first, as dup3() does, which makes the table larger. (Tried.) [attach.c]
- 945 (low): Each exec() leaks the memory of all descriptors with O_CLOEXEC. Fix: In fixup_close(), take a reference before release (i), and afterwards delete fh if dec_refcnt () returns 0 or less. Tried with a changed DLL: the heap doesn't grow anymore. [execleak.c]
- 760 (low): access ("/dev/dsp") fails with ENOENT while the process has /dev/dsp open. Fix: Call fh->set_name (pc) in line 760, and use dev ().name () instead of native () in line 767. (Tried.) [dspaccess.c]
- Listed elsewhere: 412 (fhandler/serial.cc:244, redir.sh).

## winsup/cygwin/flock.cc

Programs: `work/flock/`

- 1356 (high): Two or more processes waiting for an abandoned flock() or fcntl() lock hang forever. Fix: Don't let waiters keep the lock's own event open: let them wait for a separate event per file that each unlock signals, still with the timeout of 100 ms. Then a lock's event disappears with its last owner. [nativelock.sh]
- 377 (high): system(), popen() and spawnv() release the caller's fcntl() lock if its descriptor has O_CLOEXEC. Fix: In del_my_locks(), if it is called after_exec in a process that was spawned (`_CH_SPAWN`, not `_CH_EXEC)`, only close the handles of POSIX locks with close_lock_obj(), as after fork(). [spawned.c]
- 1110 (high): flock() locks the wrong file if the file is deleted and created again during open(). Fix: In fhandler_base::open_fs() in fhandler/disk_file.cc, set ino from pc.get_ino_by_handle (get_handle ()) instead of pc.get_ino (). Also in fhandler/disk_file.cc. [lockfile.c]
- 847 (medium): A child's flock() and its parent's system() or exec() deadlock forever. Fix: Release the file's mutex before waiting for the thread in the parent, and let create_lock_in_parent() take the mutex itself while it changes the list. [spawnhang.c]
- 377 (medium): exec() releases the process's fcntl() locks, for a moment or for good. Fix: In del_my_locks(), if have_execed is set, only close the handles of POSIX locks without signalling them, and if the new program isn't a Cygwin program, leave these locks alone until the process ends. [execrace.c]
- 1286 (medium): fcntl (F_SETLKW) fails with EDEADLK although there is no deadlock. Fix: Remove this check, at least for OFD locks, for which Linux has none. For POSIX locks, otherwise record in shared memory who waits for whom, and follow that chain. [deadlock.c]
- 960 (medium): fcntl (F_SETLK) changes the caller's l_type, and fails with EFAULT if it's constant. Fix: In fhandler_base::fcntl() in fhandler/base.cc, check l_type, set the flag in a local copy of the struct, and copy the result back only for F_GETLK and F_OFD_GETLK. Also reported for fhandler/base.cc:1519. [constant.c]
- 1461 (medium): After the parent unlocks, a child's F_OFD_SETLK succeeds without locking, or aborts the child. Fix: At the start of lf_setlock() and lf_clearlock(), drop the OFD and BSD entries of this process whose events are signalled, as delete_lock_in_parent() does. To prevent the abort as well, take over an existing event of the same open file that isn't signalled instead of calling api_fatal(). [stale.c]
- 723 (medium): F_OFD_SETLK in a parent doesn't unlock a range that its child has locked. Fix: In create_lock_in_parent(), insert the new lock before the first entry of the list whose lf_start is larger, instead of at the head. [order.c]
- 2038 (medium): Mandatory locks with a negative l_len lock the wrong bytes, and l_len 0 often fails. Fix: Add l_len to the offset if it is negative, and use INT64_MAX minus the offset as the length if it is 0. [mandatory.c]
- 2161 (medium): Mandatory locks fail with EBUSY instead of EAGAIN if somebody else has the lock. Fix: In mand_lock(), set errno to EAGAIN if the status is STATUS_LOCK_NOT_GRANTED, before the general translation. [mandatory.c]
- 1941 (low): lockf (F_TEST) ignores mandatory locks and always reports the range as free. Fix: Call mand_lock (F_GETLK, &fl) there if mandatory_locking() is set, as for the other functions. [mandatory.c]
- 409 (low): close() doesn't release a flock() lock on a terminal. Fix: In fhandler_base::close_with_arch() in fhandler/base.cc, call del_my_locks (on_close) also before returning early because the archetype is still in use. Also reported for fhandler/base.cc:1320. [tty.c]
- 368 (low): The end of any child releases its parent's fcntl() lock on a terminal. Fix: In fhandler_pty_slave::fixup_after_fork() in fhandler/pty.cc, call del_my_locks (after_fork) if the descriptor has an ID, but not when fixup_after_exec() calls it. Also in fhandler/pty.cc. [ttychild.c]
- 1326 (low): fcntl (F_SETLKW) uses a whole CPU while it waits for some OFD locks. Fix: Only open the process if the blocking lock is a POSIX lock, not if the wanted one is; remember block->lf_flags together with block->lf_wid before the mutex is released. Otherwise use the timeout of 100 ms. [cpu.c]
- 1289 (low): fcntl() leaks memory each time it fails with EDEADLK or ENOLCK. Fix: Before each return of EDEADLK or ENOLCK in lf_setlock() where the lock isn't linked yet, add it to the clean list: lock->lf_next = `*clean`; `*clean` = lock. [leak.c]

## winsup/cygwin/ntea.cc

Programs: `work/ntea/`

- 117 (high): On Samba shares, getxattr() returns the first attribute's value for every name. Fix: Walk the returned chain with the unused macro NEXT_FEA: for a name, look for the entry with that name; for a list, ask for all entries at once (ReturnSingleEntry FALSE) and walk them. If a name was given, turn STATUS_NO_EAS_ON_FILE into ENOATTR. A changed DLL that does this gave the right results on Samba 4.25 and on NTFS. [samba.sh]
- 307 (high): setxattr() with more than 65535 bytes deletes or truncates the attribute and reports success. Fix: At the start of write_ea(), fail with E2BIG if size > XATTR_SIZE_MAX, and with ENOSPC if it is exactly 65536, because EaValueLength can't hold that. [bigvalue.c]
- 196 (high): listxattr() returns 0 or a partial length instead of ERANGE if the buffer is too small. Fix: Set ret = -1 before `__leave` in that branch. [erange.c]
- 222 (medium): listxattr() silently leaves out attributes when the file's attributes change or two threads list them. Fix: Get the whole list with one NtQueryEaFile() call (ReturnSingleEntry FALSE) and walk it with NEXT_FEA; a changed DLL that did this had 0 incomplete lists. Thousands of tiny attributes need about 96 KB, so use a larger buffer on STATUS_BUFFER_OVERFLOW. [listrace.c]
- 508 (medium): setxattr() doesn't follow symlinks. Fix: Use PC_SYM_FOLLOW in setxattr(). (Tried.) [follow.c]
- 74 (medium): llistxattr(), lgetxattr(), lsetxattr() and lremovexattr() fail on symlinks or act on their target. Fix: When opening by path, add FILE_OPEN_REPARSE_POINT if pc.is_known_reparse_point (), as sec/base.cc and syscalls.cc do. Tested with a changed DLL; NTFS can store attributes on such symlinks. [lsymlink.c]
- 290 (low): setxattr(XATTR_CREATE) overwrites an existing attribute if the file can't be read. Fix: With XATTR_CREATE, only go on if read_ea() failed with ENOATTR, and otherwise return its error. With removexattr(), go on if it failed with EACCES, and let NtSetEaFile() decide. [unreadable.c]
- 279 (low): setxattr() with a NULL value and a nonzero size stores bytes from the stack. Fix: In write_ea(), fail with EFAULT if value is NULL and size isn't 0. [nullvalue.c]
- 289 (low): setxattr(XATTR_CREATE) succeeds in two processes at once. Fix: Windows has no atomic call for this, so it takes a named mutex per file (volume and inode number) around the check and NtSetEaFile() in write_ea(). It may not be worth it. [createrace.c]

## winsup/cygwin/quotactl.cc

Programs: `work/quotactl/`

- 241 (high): quotactl(Q_GETQUOTA) returns dqb_curspace in units of 1024 bytes, not in bytes as on Linux. Fix: Delete lines 240 and 241, so that dqb_curspace is QuotaUsed in bytes. [curspace.c]
- 308 (medium): quotactl(Q_SETQUOTA) with limits of 0 blocks all writes, instead of removing the limits. Fix: Convert in both directions, for users (lines 233-238, 308-313) and for the default limits (lines 192-198, 271-276): 0 from the program becomes -1 for Windows, and -1 from Windows becomes 0. Go on accepting UINT64_MAX as "no limit", because existing Cygwin programs may use it. [zero.c]
- 115 (medium): quotactl() always fails with EACCES for ordinary users, even for their own quota. Fix: For Q_GETQUOTA, Q_GETFMT, Q_GETINFO and Q_SYNC, append only `L"\\"` to the device path and open that root directory with FILE_READ_DATA. Keep the path of $Quota for the commands that change something, and don't ask for FILE_WRITE_DATA for Q_SYNC, which does nothing anyway. [user.c]
- 233 (medium): quotactl(Q_GETQUOTA) reports limits of 0 for a user who owns nothing on the disk yet. Fix: After NtQueryQuotaInformationFile in Q_GETQUOTA, if ChangeTime, QuotaUsed, QuotaThreshold and QuotaLimit are all 0, there is no entry: take both limits from the default ones, which FileFsControlInformation returns. [noentry.c]
- 325 (medium): quotactl() never closes its handle, which also keeps the volume from being locked. Fix: Put the switch after NtOpenFile into braces and call NtClose (fh) behind it, still inside the "if (NT_SUCCESS (status))". All branches leave the switch with break, so one call is enough. [leak.c]
