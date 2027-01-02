# Directories that Cygwin makes up

[Known bugs in winsup](../Known%20bugs%20in%20winsup.md) explains this list.

## winsup/cygwin/fhandler/virtual.cc

[Programs and details](../../prime/bugs/fhandler-virtual/bugs.md)

- 135 (medium): lseek() on /proc files accepts negative offsets; read() then returns memory before the buffer. Fix: Compute the new offset in a local variable; if it is negative, fail with EINVAL and leave position alone. Also in fhandler/mqueue.cc. [seekneg.c]
- 130 (medium): lseek() on a directory of /proc fails without errno, and crashes for `/proc/registry/HKEY_*`. Fix: Only call fill_filebuf() if !pc.isdir () (not diropen, which fhandler_procsys::open() doesn't set). With that in a changed DLL, all these cases worked. Also reported for fhandler/process.cc:361, fhandler/dev_disk.cc:911. [seekdir_fd.c]
- 130 (medium): lseek() in two threads on one /proc descriptor corrupts the DLL's heap, process hangs or crashes. Fix: Add a lock to fhandler_virtual that lseek(), read(), dup() and close() take around filebuf, filesize and position. read() must not hold it while it writes to the program's buffer, because a fault there would skip the unlock. [threads.c]
- 158 (medium): Descriptors of a /proc file made by dup() or fork() don't share the file offset. Fix: Keep the offset in a small shared memory section whose handle dup() duplicates and child processes inherit. There is no fix of one line; otherwise document the limitation. [offset.c]
- 48 (medium): fdopendir() and posix_getdents() on a /proc file succeed and list a directory. Fix: In dir.cc, let fdopendir() and posix_getdents() fail with ENOTDIR if !cfd->pc.isdir (), as opendir() does. That also fixes disk files. Also in fhandler/disk_file.cc. [fdopendir_file.c]
- 165 (medium): close() leaks memory and process handles after posix_getdents() on a directory of /proc. Fix: Call clear_getdents() in fhandler_virtual::close(). (Tried.) Also reported for fhandler/procsys.cc:479. [getdents_leak.c]
- 113 (medium): rewinddir() on /proc and /proc/PID/fd keeps showing the old processes and descriptors. Fix: Give fhandler_proc (proc.cc) a rewinddir() that replaces the winpids object in `dir->__handle`, and fhandler_process (process.cc) one that calls fill_filebuf() for the fd directory. fhandler_procsys and fhandler_dev_disk inherit this function, too, and also read their list only in opendir(). Also reported for fhandler/proc.cc:248, fhandler/process.cc:204. Also in fhandler/netdrive.cc. [rewind_stale.c]
- 153 (medium): A failed dup() frees the buffer of the original descriptor. Fix: Set the child's filebuf to NULL before calling fhandler_base::dup(). (Tried.) [dupfail.c]
- 37 (low): After execve(), posix_getdents() on an inherited /proc descriptor returns nothing or crashes. Fix: Remove the empty fhandler_virtual::fixup_after_exec(), so that the one of fhandler_base runs. (Tried.) [getdents_exec.c]
- 114 (low): After rewinddir() or seekdir(), /proc/sys and /proc/sysvipc no longer return "." and "..". Fix: Don't set the flags in rewinddir() and seekdir(), and let fhandler_dev_disk::readdir() set them, as the readdir() functions of the other tables already do. Also reported for fhandler/procsys.cc:408. [rewind_dots.c]
- 82 (low): opendir() on virtual directories leaks the DIR when it fails. Fix: If res is still NULL after the inner if, free `dir->__d_dirent`, `dir->__d_dirname` and dir. (Tried.) [opendir_leak.c]
- 90 (low): posix_getdents() sets FD_CLOEXEC on the program's descriptor. Fix: Only set the flag in the opendir() methods if fd < 0. Or let posix_getdents() in dir.cc save the flag and restore it with set_close_on_exec(). Also in fhandler/disk_file.cc. [cloexec.c]
- 253 (low): acl() on virtual files pretends that SETACL worked, and GETACL contradicts stat(). Fix: Fail with ENOTSUP for SETACL. For GETACL, call fstat() and fill the three entries from st_mode, st_uid and st_gid. [acl.c]
- Listed elsewhere: 179 (fhandler/base.cc:1288, pread_devices.c).

## winsup/cygwin/fhandler/proc.cc

[Programs and details](../../prime/bugs/fhandler-proc/bugs.md)

- 902 (high): /proc/cpuinfo overflows a 32 KB buffer with many CPUs; the process dies soon after. Fix: Use a malloc'ed buffer that grows before each CPU if fewer than about 4 KB are left, as the `__aarch64__` branch of the same function does (its margin of 1024 bytes would be too small here). [manycpus.c]
- 922 (medium): Reading /proc/cpuinfo removes the process's CPU affinity. Fix: Ask GetProcessAffinityMask() first, and only move the thread to CPUs in that mask. For the others, stay on the current CPU, print no error, and don't restore an orig_group_affinity that was never set. [affinity.c]
- 248 (medium): A DIR of /proc after fork(): readdir() fails, closedir() closes other handles of the child. Fix: In opendir(), copy only the PIDs from a local winpids object into a malloc'ed array and store that in `dir->__handle`. readdir() then reads the array, and closedir() frees it. [dirhandles.c]
- 1175 (medium): /proc/cpuinfo: "cpu cores" is the number of threads on AMD CPUs with SMT. Fix: After cus is computed, set cpu_cores = siblings / cus, which is what the line removed by 7a0496f78f60 did with siblings >> ht_bits. Shown with a copy of the code on Linux. [cpuinfo-linux.cc]
- 1285 (medium): /proc/cpuinfo: important flags are missing or misspelled, e.g. lm, pclmulqdq, avx512_vnni. Fix: Remove the is_amd and is_intel conditions around the CPUID words 0x80000001 edx and ecx and 7 ecx and edx, since each bit is only set if the CPU has the feature, and correct the two names. [flags.c]
- 321 (medium): open() of /proc directories and files with O_RDWR succeeds. Fix: Test (flags & O_ACCMODE) != O_RDONLY in lines 321, 348 and 377, and in the same places of the other files. Also reported for fhandler/process.cc:271, fhandler/registry.cc:842, fhandler/netdrive.cc:706, fhandler/dev_disk.cc:874, fhandler/dev.cc:45. Also in fhandler/cygdrive.cc, fhandler/procnet.cc, fhandler/procsysvipc.cc. [rdwr.c]
- 544 (low): /proc/stat only shows the CPUs of one processor group, at most 64. Fix: Loop over `__get_group_count` () groups, and call NtQuerySystemInformationEx() with the number of the group as its input for each of them. Only read.
- 515 (low): /proc/uptime divides the idle time by the number of CPUs. Fix: Don't divide spi->IdleTime by wincap.cpu_count (). [uptime.c]
- 143 (low): /proc accepts wrong spellings of a PID, such as /proc/+123 or /proc/4294967419. Fix: Return FH_NADA unless the first character is a digit from 1 to 9 and the unsigned long result is at most INT_MAX. [pidname.c]
- 391 (low): Files of /proc opened with O_APPEND are read from their end. Fix: Always set position to 0, here and in the other files. Also reported for fhandler/process.cc:312. Also in fhandler/procnet.cc, fhandler/procsysvipc.cc, fhandler/registry.cc. [append.c]
- 219 (low): st_nlink of /proc is too small by 2. Fix: Set PROC_DIR_COUNT to 6, or count the entries of type virt_directory in proc_tab, without "." and "..". [nlink.c]
- 154 (low): stat ("/proc/PID") reads behind the end of the path, so st_dev changes. Fix: Compare with "/fd/" at e instead of "fd/" at ++e, and check e[4] instead of e[3]. [stdev.c]
- Listed elsewhere: 2286 (sysconf.cc:948, nopagefile.c), 248 (fhandler/virtual.cc:113, rewind_stale.c).

## winsup/cygwin/fhandler/process.cc

[Programs and details](../../prime/bugs/fhandler-process/bugs.md)

- 417 (high): stat ("/proc/PID/fd/N/x") frees a buffer twice if N isn't a directory. Fix: Set destbuf = NULL after the cfree() in the ENOTDIR case, and for safety also after the one at line 388. With that, the program works. [fd_trailing.c]
- 648 (medium): Reading /proc/PID/maps hangs, unkillably, while a debugger has stopped PID. Fix: In the constructor of heap_info, return early if the target is being debugged (NtQueryInformationProcess() with ProcessDebugPort). Only the "[win heap N]" labels are then missing. [maps_debugged.sh]
- 1235 (medium): /proc/PID/stat shows an RSS that is 16 times too large. Fix: Divide WorkingSetSize by wincap.allocation_granularity () instead of wincap.page_size (). (Tried.) [rss.c]
- 1544 (medium): /proc/PID/stat and status show new, running processes as zombies with 0 threads. Fix: If the process isn't in the saved list, get a new list and look again before returning 'Z'. (Tried.) [newborn_zombie.c]
- 1251 (medium): cutime and cstime in /proc/PID/stat are the process's own times, not its children's. Fix: Print the times and the page faults from p->rusage_children, which is in the shared memory of each process, for fields 11, 16 and 17. [children_times.c]
- 1231 (medium): The start time in /proc/PID/stat changes, and utime restarts at 0, after exec. Fix: Keep the creation time of the first Windows process, and the CPU time used before exec, in `_pinfo`, pass them on at exec, and print them here. [exec_start.c]
- 560 (medium): /proc/PID/exe leads to the wrong file if "foo" exists beside "foo.exe". Fix: For the link "exe", keep ".exe" if a file with the shorter name exists, or always. [exe_link.c]
- 216 (medium): readdir() in /proc/PID returns a d_ino that isn't the st_ino of the file. Fix: In sys_mbstouni() in local_includes/wchar.h, whose only caller is hash_path_name(), don't count the trailing NUL in Length. Also reported for fhandler/netdrive.cc:653, fhandler/disk_file.cc:2261. Also in fhandler/proc.cc, local_includes/wchar.h, path.cc. [d_ino.c]
- 444 (low): /proc/PID/uid, gid and status print IDs from 2147483648 on as negative numbers. Fix: Use %u for uid and gid in format_process_uid(), format_process_gid() and format_process_status(). [high_uid.sh]
- 540 (low): /proc/PID/cmdline and environ print made-up text instead of an empty string or nothing. Fix: In both functions, only use the replacement if the process is alive and destbuf is NULL because of an error. Return 0 bytes for a zombie and for an empty environment. [cmdline_text.c]
- 1439 (low): Reading /proc/PID/mounts or mountinfo overwrites what getmntent() has returned. Fix: Let the internal getmntent functions in mount.cc fill buffers that the caller passes, or save and restore mntbuf and its strings here, as with drivemappings. [mntent_buf.c]
- 1312 (low): /proc/PID/status of a Windows program shows the reader's own signal masks. Fix: In `_pinfo::siginfo()` in pinfo.cc, leave the masks at 0 if the process has the state PID_NOTCYGWIN. Also reported for pinfo.cc:1043. [native_sig.c]
- 1284 (low): /proc/PID/status and stat show 0 threads for a stopped process. Fix: Call get_process_state() for stopped processes, too, and set the state to 'T' afterwards, both here and in format_process_stat() (line 1157). [stopped_threads.c]
- Listed elsewhere: 426 (path.cc:855, procfd_link.c), 271 (fhandler/proc.cc:321, rdwr.c), 312 (fhandler/proc.cc:391, append.c), 204 (fhandler/virtual.cc:113, rewind_stale.c), 361 (fhandler/virtual.cc:130, seekdir_fd.c).

## winsup/cygwin/fhandler/procsys.cc

[Programs and details](../../prime/bugs/fhandler-procsys/bugs.md)

- 199 (medium): Below /proc/sys, symlinks on a real disk, and everything behind them, look like character devices. Fix: In exists(), also return virt_fsfile for STATUS_IO_REPARSE_TAG_NOT_HANDLED, STATUS_BAD_NETWORK_PATH and STATUS_BAD_NETWORK_NAME, so that path_conv looks at the file as usual. With a DLL changed like this, all cases worked. [reparse.c]
- 109 (medium): stat() on a named pipe below /proc/sys connects to the pipe's server and takes its instance. Fix: Before NtOpenFile(), recognize paths below \Device\NamedPipe\ and look up the name there with NtQueryDirectoryFile() (the directory can be listed) instead of opening the pipe. Return virt_pipe if it is found. [pipe_stat.c]
- 357 (medium): opendir() on a directory below /proc/sys leaks a handle each time. Fix: Call NtClose (dir_hdl) on success, too, e.g. right after the loop that reads the directory, and drop it from the error path behind that. Tried out: no leak anymore. [dirleak.c]
- 336 (medium): opendir() on an empty directory below /proc/sys fails with ENMFILE. Fix: If the status is STATUS_NO_MORE_ENTRIES, set context to 0 and leave the loop as if it had succeeded. (Tried.) [emptydir.c]
- 58 (low): access() says that nobody may read /proc/sys, whose mode is always drwxrwx---. Fix: In exists(), if buf is set, open the root directory `"\\"` with READ_CONTROL and call get_object_attribute(), as for other directories, before returning virt_rootdir. [access.c]
- 241 (low): readlink() below /proc/sys returns nonsense if the target doesn't begin with a backslash. Fix: Add "/proc/sys" only if the target is empty or begins with a backslash. Add "/proc/sys/GLOBAL??/" if it begins with a drive letter and a colon, and return anything else unchanged. [relative.c]
- 113 (low): Files with characters like * or ? in their names can't be found through /proc/sys. Fix: In path.cc, once exists() has found a real file system at some inner component, call transform_chars() on the part of the native path behind it. exists() must also return virt_fsfile instead of virt_none for STATUS_OBJECT_NAME_INVALID if the parent isn't an object directory. [special.c]
- 121 (low): lstat() fails with ENOENT for devices that readdir() lists in /proc/sys/Device. Fix: Remember whether NtOpenDirectoryObject() on the path itself returned STATUS_OBJECT_TYPE_MISMATCH. If so, and if internal is true, return virt_chr for the "not found" and "name invalid" errors of NtOpenFile(). [unopenable.c]
- 345 (low): opendir() fails with EFBIG for object directories with more than a few thousand objects. Fix: Keep doubling the buffer until the status isn't STATUS_MORE_ENTRIES or realloc() fails, instead of stopping after 4 rounds. [bigdir.c]
- 35 (low): stat() shows objects with non-ASCII names below /proc/sys as directories. Fix: Convert the path with sys_mbstowcs() in mk_unicode_path(), then replace the slashes. (Tried.) [nonascii.c]
- 466 (low): open() below /proc/sys fails with EBADF for events and keys, and with O_PATH. Fix: With O_PATH, set the flags, call nohandle (true) and return 1, as for directories. Otherwise, change the errno to ENXIO if fhandler_base::open() failed because the object isn't a file. [opath.c]
- 216 (low): lseek() on an open device below /proc/sys always fails, without setting errno. Fix: Add fhandler_procsys::lseek(), which calls fhandler_base::lseek() if there is a handle. For directories, which have none, let it only set the position. [seekdev.c]
- 382 (low): readdir() below /proc/sys returns a d_ino that is never the st_ino of the entry. Fix: Add `L"\\"` to the hash before the name, unless the directory is /proc/sys itself, and make sys_mbstouni() (wchar.h) return the length without the NUL, as its comment says. Hashing the separator and dbi->ObjectName instead was tried out: all numbers match. Also in dir.cc. [dino.c]
- 380 (low): readdir() in /proc/sys/BaseNamedObjects returns names with a slash, which nothing can open. Fix: Encode a slash in an object's name as %2f (and % as %25) in readdir(), and decode it in mk_unicode_path(), as registry.cc does for keys. [slash.c]
- Listed elsewhere: 479 (fhandler/virtual.cc:165, getdents_leak.c), 408 (fhandler/virtual.cc:114, rewind_dots.c).

## winsup/cygwin/fhandler/registry.cc

[Programs and details](../../prime/bugs/fhandler-registry/bugs.md)

- 29 (high): readdir() leaves out registry values 2048 to 4095 of a key. Fix: Make `__d_position` a plain counter, and keep the number of subkeys (or the value index and the flag) in the object behind `__d_internal`, next to the hash table. telldir() then returns the whole position. [manyvalues.c]
- 819 (medium): After fork(), a descriptor of HKEY_CURRENT_USER has a foreign handle in the child; close() closes other files. Fix: In the branch for root keys, call set_close_on_exec (!!(flags & O_CLOEXEC)) after set_handle() if the handle is a real one, as the branch for other keys does. [forkroot.c]
- 874 (medium): dup() of a value directly below HKEY_LOCAL_MACHINE or HKEY_PERFORMANCE_DATA fails and frees its buffer. Fix: After set_handle (handle) in open(), call nohandle (true) if handle >= HKEY_CLASSES_ROOT. Also let fhandler_virtual::dup() set the child's `filebuf` to NULL if fhandler_base::dup() fails. [perfdup.c]
- 953 (medium): open() of a registry value larger than 1.5 MB aborts the program. Fix: Use cmalloc() and crealloc(), and let open() fail with ENOMEM or EFBIG if they return NULL. To support such values, the buffer would have to come from elsewhere than the cygheap. [bigvalue.c]
- 615 (medium): After fork(), readdir() in the child fails, and closedir() can close another file. Fix: Make the handle inheritable after open_key() in readdir(), with SetHandleInformation (..., HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT). [forkdir.c]
- 953 (medium): Each open() and lseek() of a registry value leaks memory of the value's size. Fix: Call cfree (tmpbuf) on all ways out, and cfree() an existing `filebuf` before assigning a new one. malloc() and free() would do for tmpbuf, as in fstat(). [leak.c]
- 907 (medium): close() of a descriptor of /proc/registry itself fails with EACCES. Fix: In close(), only call RegCloseKey() if the handle is not NULL. [closeroot.c]
- 659 (medium): readdir() returns garbage names for values whose names have 256 characters or more. Fix: On ERROR_MORE_DATA, advance the position, reset buf_size and `goto retry`, as after a failed encode_regname(). exists() must not compare `buf` in that case, either. [longname.c]
- 174 (medium): Keys and values with emoji in their names get wrong names from readdir(). Fix: Pass both units to sys_wcstombs() at once if src[si] is a high surrogate and src[si + 1] a low one, and then skip the second. [emoji.c]
- 1108 (low): lseek() fails after dup() of a value below HKEY_CLASSES_ROOT. Fix: In dup(), copy the lowest two bits of the original handle to the new one; the kernel ignores them. The same is needed after fork() with O_CLOEXEC, which duplicates the handle, too. [hkcrdup.c]
- 1089 (low): The beginning of a root key's name works like the whole name, and leaks handles. Fix: Compare the whole component with the name (compute its length before skipping the slash, and check that registry_listing[i] ends there), and leave the loop at the first match. [prefix.c]
- 959 (low): A value that grows while open() reads it appears as an empty file. Fix: On ERROR_MORE_DATA, free the buffer and try again with the new size. Return false for other errors. [growing.c]
- 298 (low): A REG_MULTI_SZ value is cut off at the first empty string. Fix: Remove the special case for an empty string, and go on until nwc characters have been converted. [multihole.c]
- 1068 (low): A value named A\B is taken for the subkey B of subkey A. Fix: In open_key(), fail with ENOENT if a component that is to be opened as a key contains a backslash. Let key_exists() return false for such names. [backslash.c]
- 971 (low): A string value without data reads as one random byte. Fix: Set filebuf[bufalloc - 1] = '\0' after the conversion of a string. [empty.c]
- 681 (low): readdir() can return "@%val" instead of "@" in a key with many subkeys. Fix: Check buf[0] before calling key_exists(). [atval.c]
- 971 (low): Characters U+F080 to U+F0FF in the data of a value read as invalid bytes. Fix: Use sys_wcstombs_no_path() for the data of values, in all places. [privuse.c]
- Listed elsewhere: 842 (fhandler/proc.cc:321, rdwr.c).

## winsup/cygwin/fhandler/dev.cc

[Programs and details](../../prime/bugs/fhandler-dev/bugs.md)

- 271 (medium): rewinddir(), seekdir() and lseek() on /dev lose all disks (sda, sda1 ...). Fix: Set drive = part = 0 in rewinddir(), and in opendir() next to the assignment of devidx at its end, instead of only in the branch for a missing /dev. (Tried.) [rewinddir.c]
- 229 (medium): readdir() on /dev writes 29 or more wchar_t into a buffer of 17. Fix: Declare it as WCHAR buf[sizeof (`L"\\Device\\Harddisk127\\Partition63"`) / sizeof (WCHAR)]. The similar buffer of char in device::parse() in devices.in has 33 bytes and needs at most 32, so it is just large enough. [overflow.sh]
- 120 (medium): fdopendir() of /dev finds no devices, and find /dev fails, without a dev directory on disk. Fix: In fhandler_dev::opendir(), don't call fhandler_disk_file::opendir() if fd >= 0 and dir_exists is false, so that the branch for the virtual directory runs. (Tried.) [nodev.sh]
- 250 (medium): telldir() on /dev returns the same position after each disk, so seekdir() goes wrong. Fix: Add `++dir->__d_position` where a disk is returned, next to ++part. This needs the fix of rewinddir(), too, because seekdir() starts with that. Both were tried together with a changed DLL, and they work. [telldir.c]
- 189 (low): readdir() on /dev lists files with device names twice, e.g. zero, urandom and sda. Fix: Instead of bsearch(), call parse() of a new device object with "/dev/" plus the name, and return the file only if the result is FH_FS. That also knows the disks, and device_cmp() can go; (Tried.) [dups.sh]
- 220 (low): readdir() returns the same wrong d_ino for /dev/fd, stdin, stdout and stderr. Fix: If the major number is DEV_VIRTFS_MAJOR, set d_ino to readdir_get_ino (cdev->name (), false), which asks for the real st_ino. Tried with a changed DLL, and the four numbers are right then. [ino.c]
- Listed elsewhere: 45 (fhandler/proc.cc:321, rdwr.c).

## winsup/cygwin/fhandler/dev_disk.cc

[Programs and details](../../prime/bugs/fhandler-dev_disk/bugs.md)

- 293 (high): /dev/disk/by-uuid: query fails on a busy NTFS volume, then Windows writes to dead stack memory. Fix: Open the volume with READ_CONTROL | SYNCHRONIZE and FILE_SYNCHRONOUS_IO_NONALERT. With that, 0 of 11760 listings were wrong. Also in fhandler/disk_file.cc. [uuid.c]
- 500 (medium): Each lookup or opendir() below `/dev/disk/by-*` leaks a handle per additional disk. Fix: Close devhdl (and set it to nullptr) in the inner loop, before NtOpenFile() for the next disk. With that, the program reports no leaked handles. [handleleak.c]
- 639 (medium): /dev/disk/by-label lists labels that can't be opened if two other volumes share a label. Fix: Call qsort() with by_id_compare_name once more after marking the duplicates. With that, the program prints ok. Only shown with a changed DLL. [labels.c]
- 843 (low): readdir() after seeking past the end of `/dev/disk/by-*` returns foreign memory, can overflow d_name. Fix: Keep the number of entries with the table, e.g. in a header in front of it, and return ENMFILE if the position is beyond it. [seekend.c]
- 846 (low): readdir() below /dev/disk returns other inode numbers than stat(). Fix: Set de->d_ino in fhandler_dev_disk::readdir() to the hash of the directory's path, "/" and the name, as get_ino() computes it for the entry itself. Also in fhandler/proc.cc. [dino.c]
- 766 (low): The inode number of /dev/disk is 0. Fix: Give "/dev/disk" the native name "/dev/disk" in winsup/cygwin/devices.in (and the generated devices.cc), as conv_to_win32_path() does for the paths below it. [inozero.c]
- 764 (low): lstat() reports size 0 for the links below `/dev/disk/by-*`. Fix: In fstat(), if loc_is_link, call fill_filebuf() and set st_size to strlen (filebuf). [linksize.c]
- 810 (low): rewinddir() on `/dev/disk/by-*` keeps showing the disks and labels of opendir(). Fix: Add fhandler_dev_disk::rewinddir(), which frees the table, makes a new one as opendir() does, and then calls fhandler_virtual::rewinddir(). Only shown with a changed DLL. [rewind.c]
- Listed elsewhere: 874 (fhandler/proc.cc:321, rdwr.c), 911 (fhandler/virtual.cc:130, seekdir_fd.c).

## winsup/cygwin/fhandler/netdrive.cc

[Programs and details](../../prime/bugs/fhandler-netdrive/bugs.md)

- 628 (high): A failed opendir() of a netdrive directory leaves an open descriptor whose fhandler is freed. Fix: Collect the entries into a dir_cache first, and call fhandler_virtual::opendir() only if that worked. Or, on failure with fd < 0, close the fhandler and release `dir->__d_fd` from the table; in both cases, delete the dir_cache. [leak.c]
- 627 (medium): opendir("//") crashes if the descriptor table is full or the path is too long. Fix: Return NULL if fhandler_virtual::opendir() returned NULL, before setting `dir->__handle`. [emfile.c]
- 502 (medium): After a signal early in opendir("//"), the next opendir("//") hangs forever. Fix: Don't kill thread_netdrive_wsd(). Replace its Sleep (3000) with a wait for an event that the caller sets when a signal arrives, and let the caller then wait until the thread has ended by itself. [interrupt_hang.c]
- 550 (medium): opendir("//") reports success with almost no entries if a signal interrupts it. Fix: Return EINTR if ndi.err is EINTR, whatever the cache contains, and add "wsl$" only if the search wasn't interrupted. [interrupt.c]
- 712 (medium): open() of a computer that doesn't exist succeeds instead of failing with ENOENT. Fix: At the start of fhandler_netdrive::open(), fail with ENOENT if !pc.exists (). [nohost.c]
- 550 (low): With the NFS client, opendir() of a server without visible shares fails with a stale error. Fix: Set ndi.err to 0 before each new attempt in create_thread_and_wait(). Only shown with a changed DLL. [nfs.c]
- 680 (low): seekdir() to a position after "." or ".." makes readdir() return them again. Fix: Call ::readdir (dir) in the loop, and stop when it returns NULL, as fhandler_disk_file::seekdir() does. [seekdir.c]
- 712 (low): read() from a descriptor of "//" or "//server" returns 0 instead of failing with EISDIR. Fix: Set diropen = true in fhandler_netdrive::open(). Also in fhandler/cygdrive.cc. [read.c]
- 567 (low): //TSCLIENT and //WSL$ don't exist, although //tsclient and //wsl$ do. Fix: Use strcasecmp() for both comparisons. [case.sh]
- Listed elsewhere: 653 (fhandler/process.cc:216, d_ino.c), 706 (fhandler/proc.cc:321, rdwr.c).
