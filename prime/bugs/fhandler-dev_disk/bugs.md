# Bugs found in winsup/cygwin/fhandler/dev_disk.cc

[README.md](../README.md) explains this.

## stat() of a name longer than 255 characters below `/dev/disk/by-*` overflows the stack

- Line 724, high, ran on Windows.
- Problem: init_dev_disk() copies the last component of the path with strcpy() into by_id_entry.name, which has 256 bytes and is on the stack. Nothing has checked the length of the component before, so up to about 4000 bytes of the caller's choice overwrite the stack. Every call that resolves such a path does this (stat, open, access, readlink ...).
- Example: stat("/dev/disk/by-id/" + 1000 * 'a') kills the process with SIGSEGV, and with 300 to 600 characters it fails with EFAULT. On Linux it fails with ENAMETOOLONG. `[ -e /dev/disk/by-id/$(printf %01500d 0) ]` kills bash.
- Fix: Before the table is made, set loc to invalid_loc and return if strlen (path + dirlen + 1) > NAME_MAX. With a check like this, the program prints ok.
- Run: `./run fhandler-dev_disk/longname.c`
- Printed:

		BUG: stat() of a long name crashed 2 times, expected ENAMETOOLONG or ENOENT

## /dev/disk/by-uuid: query fails on a busy NTFS volume, then Windows writes to dead stack memory

- Line 293, high, ran on Windows.
- Problem: partition_to_label_or_uuid() opens the volume for asynchronous I/O with READ_CONTROL only, without SYNCHRONIZE. If NTFS can't answer FSCTL_GET_NTFS_VOLUME_DATA at once, DeviceIoControl() can't wait for the answer and fails with ERROR_ACCESS_DENIED, so the volume gets the short name for other file systems, or a wrong one. Later Windows still writes the result into ioctl_buf and the IO_STATUS_BLOCK into the stack frame that DeviceIoControl() has left, which corrupts whatever is there by then.
- Example: List /dev/disk/by-uuid in a loop while other processes create and delete files on C:. In 1 to 1.5% of the listings, 16E44FDBE44FBC2D is missing, and E44F-BC2D or even the meaningless 0FDA-07FF is there instead. Looking up the right name uses the same table, so it fails with ENOENT then. stackwrite.c makes the same Windows calls directly: 187 of 257234 calls failed with error 5, and the stack changed afterwards in all 187 cases.
- Fix: Open the volume with READ_CONTROL | SYNCHRONIZE and FILE_SYNCHRONOUS_IO_NONALERT. With that, 0 of 11760 listings were wrong.
- Also in: fhandler/disk_file.cc
- Run: `T=60 ./run fhandler-dev_disk/uuid.c`
- Printed:

		BUG: 121 of 8529 listings of /dev/disk/by-uuid had other names, expected always the same

## Each lookup or opendir() below `/dev/disk/by-*` leaks a handle per additional disk

- Line 500, medium, ran on Windows.
- Problem: get_by_id_table() closes devhdl only before the next NtQueryDirectoryObject() and at the end. But one such call returns all disks at once, and the inner loop overwrites devhdl for each disk. So the handles of all disks but the last one stay open until the process ends.
- Example: On a PC with 2 disks, 100 times stat("/dev/disk/by-drive/c"), or 100 times opendir() and closedir() of any `by-*` directory, leaves 100 more handles open. Expected: 0.
- Fix: Close devhdl (and set it to nullptr) in the inner loop, before NtOpenFile() for the next disk. With that, the program reports no leaked handles.
- Run: `./run fhandler-dev_disk/handleleak.c`
- Printed:

		BUG: 700 handles leaked with 2 disks, expected 0

## /dev/disk/by-label lists labels that can't be opened if two other volumes share a label

- Line 639, medium, ran on Windows with a changed DLL.
- Problem: After sorting, get_by_id_table() appends "#0", "#1" ... to names that occur more than once, but doesn't sort again. Spaces, '!' and '"' sort before '#', so the table is out of order if another label continues the duplicate one with such a character, and bsearch() in init_dev_disk() misses entries. More than 10 duplicates have the same effect, because "#10" sorts before "#2".
- Example: Three volumes with the labels DATA, DATA and "DATA 2": readdir() lists "DATA 2", but lstat("/dev/disk/by-label/DATA 2") fails with ENOENT. Expected: success.
- Fix: Call qsort() with by_id_compare_name once more after marking the duplicates. With that, the program prints ok.
- Printed:

		BUG: readdir() lists 'DATA 2', but lstat() fails, expected success (the changed DLL only takes the labels from an environment variable, see labels.diff next to the program)

## readdir() after seeking past the end of `/dev/disk/by-*` returns foreign memory, can overflow d_name

- Line 843, low, ran on Windows.
- Problem: readdir() uses `__d_position` - 2 as an index into the table without knowing the table's size. After seekdir() or lseek() to a position past the end, it reads behind the allocated memory. strcpy() then copies what is there into d_name, whatever its length, which can also overflow the dirent on the heap.
- Example: Read /dev/disk/by-id to the end with posix_getdents(), lseek() to 3 past the end, and call posix_getdents() again. It returns 99960 bytes of garbage entries whose names come from the program's own heap. Other positions give EFAULT. Linux returns 0.
- Fix: Keep the number of entries with the table, e.g. in a header in front of it, and return ENMFILE if the position is beyond it.
- Run: `./run fhandler-dev_disk/seekend.c`
- Printed:

		BUG: 10 reads behind the end of the directory returned garbage or EFAULT, expected 0 each time

## readdir() below /dev/disk returns other inode numbers than stat()

- Line 846, low, ran on Windows.
- Problem: fhandler_dev_disk::readdir() leaves d_ino at 0, so readdir_worker() in dir.cc computes it. That function hashes the directory's inode number, a backslash and the name, but st_ino is the hash of the whole path with slashes. So the two never agree.
- Example: For each entry of /dev/disk and /dev/disk/by-id, compare d_ino with st_ino from fstatat(AT_SYMLINK_NOFOLLOW): all 13 differ. On Linux, all are equal.
- Fix: Set de->d_ino in fhandler_dev_disk::readdir() to the hash of the directory's path, "/" and the name, as get_ino() computes it for the entry itself.
- Also in: fhandler/proc.cc
- Run: `./run fhandler-dev_disk/dino.c`
- Printed:

		BUG: d_ino != st_ino for 13 of 13 entries below /dev/disk, expected 0

## The inode number of /dev/disk is 0

- Line 766, low, ran on Windows.
- Problem: The entry for "/dev/disk" in devices.in has an empty native name, so the native path of the directory is empty, and get_ino() hashes an empty string to 0. Programs take 0 for "unknown" or "no entry". d_ino is 0, too, for "." in /dev/disk and for ".." in `/dev/disk/by-*`.
- Example: stat("/dev/disk") gives st_ino 0, and `ls -lai /dev/disk` prints "?" as the inode number of ".". Expected: a number other than 0, as for /dev/disk/by-id.
- Fix: Give "/dev/disk" the native name "/dev/disk" in winsup/cygwin/devices.in (and the generated devices.cc), as conv_to_win32_path() does for the paths below it.
- Run: `./run fhandler-dev_disk/inozero.c`
- Printed:

		BUG: /dev/disk: st_ino 0, d_ino of "." 0, expected something other than 0

## open() of /dev/disk directories with O_RDWR succeeds instead of failing with EISDIR

- Line 874, low, ran on Windows. The list has it at winsup/cygwin/fhandler/proc.cc:321, because [that file](../fhandler-proc/bugs.md) has the same bug.
- Problem: fhandler_dev_disk::open() checks `flags & O_WRONLY`. But O_RDWR is 2 and O_WRONLY is 1, so O_RDWR passes.
- Example: open("/dev/disk", O_RDWR) returns a descriptor. Linux fails with EISDIR, and so does Cygwin with O_WRONLY or for a directory on disk.
- Fix: Check (flags & O_ACCMODE) != O_RDONLY instead.
- Also in: fhandler/proc.cc, fhandler/process.cc, fhandler/procnet.cc, fhandler/procsysvipc.cc, fhandler/registry.cc, fhandler/cygdrive.cc, fhandler/netdrive.cc, fhandler/dev.cc
- Run: `./run fhandler-dev_disk/rdwr.c`
- Printed:

		BUG: open ("/dev/disk", O_RDWR) = 3, expected -1 and EISDIR

## lstat() reports size 0 for the links below `/dev/disk/by-*`

- Line 764, low, ran on Windows.
- Problem: fstat() never sets st_size for the links. POSIX says that it is the length of the target, and Linux does that for these links. A program that allocates st_size + 1 bytes for readlink(), which is a common pattern, gets a truncated target.
- Example: lstat() of a link to ../../sda gives st_size 0, while readlink() returns 9. Linux returns the same number for both.
- Fix: In fstat(), if loc_is_link, call fill_filebuf() and set st_size to strlen (filebuf).
- Run: `./run fhandler-dev_disk/linksize.c`
- Printed:

		BUG: lstat ("/dev/disk/by-id/sas-QEMU_QEMU_HARDDISK_0x818810e28679e3e7de3877e0bdc1da9d"): st_size 0, expected 9, the length of the target

## rewinddir() on `/dev/disk/by-*` keeps showing the disks and labels of opendir()

- Line 810, low, ran on Windows with a changed DLL.
- Problem: opendir() stores the table, and the class has no rewinddir() of its own, so fhandler_virtual::rewinddir() only resets the position. POSIX requires rewinddir() to refer to the current state of the directory, as a new opendir() would. A program that keeps the directory open and rewinds it never sees a new disk or label.
- Example: opendir("/dev/disk/by-label"), change a label from OLD to NEW, rewinddir(), readdir(): it returns OLD. Expected: NEW.
- Fix: Add fhandler_dev_disk::rewinddir(), which frees the table, makes a new one as opendir() does, and then calls fhandler_virtual::rewinddir().
- Printed:

		BUG: after rewinddir (), readdir () returns OLD, expected NEW (the changed DLL only takes the labels from an environment variable, see labels.diff next to the program)

## lseek() on a /dev/disk directory fails without setting errno

- Line 911, low, ran on Windows. The list has it at winsup/cygwin/fhandler/virtual.cc:130, because [that file](../fhandler-virtual/bugs.md) has the same bug.
- Problem: fhandler_virtual::lseek() returns -1 if fill_filebuf() returns false, which fhandler_dev_disk::fill_filebuf() always does for directories, without setting errno. So lseek() fails, and errno keeps an old value. It only works after posix_getdents() has been called on the descriptor.
- Example: fd = open("/dev/disk/by-id", O_RDONLY); errno = 0; lseek(fd, 0, SEEK_SET) returns -1 with errno 0. Linux returns 0, and so does Cygwin for a directory on disk.
- Fix: The fix belongs in fhandler_virtual::lseek() in winsup/cygwin/fhandler/virtual.cc: if diropen is set, don't call fill_filebuf(), but only change the position.
- Also in: fhandler/proc.cc, fhandler/process.cc, fhandler/procnet.cc, fhandler/procsysvipc.cc, fhandler/procsys.cc
- Run: `./run fhandler-dev_disk/lseekerr.c`
- Printed:

		BUG: lseek (fd, 0, SEEK_SET) = -1, errno 0, expected 0

## What else was checked

I read all of dev_disk.cc, which is identical to upstream's, and its callers in path.cc, mount.cc, dir.cc and syscalls.cc, and ran programs for every directory below /dev/disk; the two label bugs needed a DLL that fakes volume labels, because the labels of the shared VM must not change. These suspicions were wrong: passing a UNICODE_STRING by value to %S (the ABI passes a pointer), sizeof(volpath) as a count of characters (the names are short), the size of the table, the conversion of MBR GUIDs, and the length of by-id names. I tried out fixes for the long names, by-uuid, the handle leak and the unsorted labels, and the programs then print ok; the original DLL is back in place. I couldn't check real disks without a serial number, empty card readers, disks without a partition table, or PCs with more than 2 disks.
