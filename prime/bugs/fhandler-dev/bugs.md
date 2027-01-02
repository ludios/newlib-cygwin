# Bugs found in winsup/cygwin/fhandler/dev.cc

[README.md](../README.md) explains this.

## rewinddir(), seekdir() and lseek() on /dev lose all disks (sda, sda1 ...)

- Line 271, medium, ran on Windows.
- Problem: fhandler_dev::readdir() lists the disks with the counters drive and part, which stay at the end after the first round. fhandler_dev::rewinddir() resets devidx and the position, but not these two, so the second round has no `sd*` entries. opendir() only resets them if /dev doesn't exist on disk, so a second fdopendir() of the same descriptor has the same fault.
- Example: d = opendir ("/dev"); read all entries; rewinddir (d); read all again: 29 entries the first time, 22 the second time, without sda, sda1, sdb ...; expected the same 29. The same happens with posix_getdents() after lseek (fd, 0, SEEK_SET), and with fdopendir() after fdclosedir() (again.c).
- Fix: Set drive = part = 0 in rewinddir(), and in opendir() next to the assignment of devidx at its end, instead of only in the branch for a missing /dev. (Tried.)
- Run: `./run fhandler-dev/rewinddir.c`
- Printed:

		BUG: first round 29 entries (7 sd*), after rewinddir() 22 entries (0 sd*), expected the same

## readdir() on /dev writes 29 or more wchar_t into a buffer of 17

- Line 229, medium, ran on Windows.
- Problem: The size of buf is computed with sizeof `*hd_pattern`, but hd_pattern is a pointer, so that is 2, not the size of the string. buf therefore has (2 + 32) / 2 = 17 elements, while `L"\\Device\\Harddisk0\\Partition0"` needs 29, and up to 32 with larger numbers. Each listing of /dev writes up to 30 bytes past the end; with today's compiler they hit the variable dev, whose name isn't used or freed afterwards, so nothing visible happens, but another stack layout could crash.
- Example: ls /dev: the first `__small_swprintf()` in the disk scan returns 28, and the first 8 bytes of the local variable dev change from 0 to 0x30006e006f0069 (the end of the text, "ion0").
- Fix: Declare it as WCHAR buf[sizeof (`L"\\Device\\Harddisk127\\Partition63"`) / sizeof (WCHAR)]. The similar buffer of char in device::parse() in devices.in has 33 bytes and needs at most 32, so it is just large enough.
- Run: `./run fhandler-dev/rewinddir.c; T=60 ./run fhandler-dev/overflow.sh`
- Printed:

		BUG: 29 wchar_t written into buf, which has 17

## fdopendir() of /dev finds no devices, and find /dev fails, without a dev directory on disk

- Line 120, medium, ran on Windows.
- Problem: If /dev doesn't exist on disk, open() gives a handle of \Device\Null and sets dir_exists to false. But fhandler_disk_file::opendir (fd) never looks at the handle of a given descriptor, so it succeeds, and dir_exists becomes true. readdir() then asks the null device for its files, and returns ".", ".." and an error instead of the devices.
- Example: In a Cygwin root without a directory dev (a private copy of Cygwin, for example; setup makes one), find /dev prints "find: '/dev': Invalid request code", and os.listdir (os.open ("/dev", os.O_RDONLY)) in Python fails with errno 54. Expected: the same 25 entries that opendir ("/dev") and ls /dev find.
- Fix: In fhandler_dev::opendir(), don't call fhandler_disk_file::opendir() if fd >= 0 and dir_exists is false, so that the branch for the virtual directory runs. (Tried.)
- Run: `./run fhandler-dev/nodev.sh`
- Printed:

		BUG: opendir() finds 25 entries, fdopendir(): [Errno 54] Invalid request code: 3, expected the same

## open ("/dev", O_RDWR) succeeds with a handle of the null device instead of EISDIR

- Line 45, medium, ran on Windows. The list has it at winsup/cygwin/fhandler/proc.cc:321, because [that file](../fhandler-proc/bugs.md) has the same bug.
- Problem: open() only tests flags & O_WRONLY, but O_RDWR is 2 and doesn't contain that bit. fhandler_disk_file::open() then does fail with EISDIR, but open() takes any failure as "/dev doesn't exist on disk" and opens \Device\Null instead. The program gets a descriptor whose read() returns 0, whose write() fails with EACCES, and whose st_dev differs from that of stat ("/dev").
- Example: open ("/dev", O_RDWR) returns 3; expected -1 with EISDIR, as on Linux and as for other directories on disk such as /usr. O_RDWR | O_CREAT does the same.
- Fix: Test (flags & O_ACCMODE) != O_RDONLY. O_TMPFILE still works then. The virtual directories have the same wrong test: open() with O_RDWR also succeeds for /cygdrive, /proc, /proc/registry, /proc/net, /proc/self/fd, /dev/disk and // (openrdwr.c).
- Also in: fhandler/cygdrive.cc, fhandler/proc.cc, fhandler/process.cc, fhandler/procnet.cc, fhandler/registry.cc, fhandler/dev_disk.cc, fhandler/netdrive.cc
- Run: `./run fhandler-dev/rdwr.c`
- Printed:

		BUG: open ("/dev", O_RDWR) = 3 and read() = 0, expected EISDIR, as for other directories: open ("/usr", O_RDWR) = -1 (Is a directory)

## telldir() on /dev returns the same position after each disk, so seekdir() goes wrong

- Line 250, medium, ran on Windows.
- Problem: readdir() increments `dir->__d_position` for each entry of the device table, but not for the disks and partitions that it finds afterwards. So telldir() returns the same value before sda, sda1, sda2 and so on, and seekdir() can't tell them apart.
- Example: Read /dev up to sda, pos = telldir (d), then seekdir (d2, pos) on a new DIR of /dev: readdir (d2) returns sda again instead of sda1. With the same DIR it returns no disk at all, because of the bug in rewinddir().
- Fix: Add `++dir->__d_position` where a disk is returned, next to ++part. This needs the fix of rewinddir(), too, because seekdir() starts with that. Both were tried together with a changed DLL, and they work.
- Run: `./run fhandler-dev/telldir.c`
- Printed:

		BUG: 7 of 29 entries have the same telldir() as the one before, seekdir() leads to a wrong entry for 6, expected 0 and 0

## readdir() on /dev lists files with device names twice, e.g. zero, urandom and sda

- Line 189, low, ran on Windows.
- Problem: readdir() wants to skip files on disk whose name is also a device, and looks for them with bsearch() and strcmp(). But the table is sorted by number (com9 before com10), and ":fifo", ":pipe" and `":ptym*"` come after zero, so bsearch() doesn't find 445 of its names, among them zero, urandom, windows, pty2 to pty126 and ttyS3 to ttyS21. The names of disks (sda ...) haven't been in the table since 2016, so they are never skipped.
- Example: Create the empty files zero, urandom, null, random, ttyS0 and sda in C:\cygwin64\dev with a Windows program or through /cygdrive/c (the old script that the comment mentions left such files): ls /dev then shows zero, urandom and sda twice, and the others once. Expected: each once.
- Fix: Instead of bsearch(), call parse() of a new device object with "/dev/" plus the name, and return the file only if the result is FH_FS. That also knows the disks, and device_cmp() can go; (Tried.)
- Run: `./run fhandler-dev/dups.sh`
- Printed:

		BUG: these appear twice in ls /dev: sda urandom zero , expected none

## readdir() returns the same wrong d_ino for /dev/fd, stdin, stdout and stderr

- Line 220, low, ran on Windows.
- Problem: readdir() uses the device number as d_ino. All four symbolic links have the device FH_DEV_FD, so each gets 0xbf (191). lstat() gives them different inode numbers, computed from their names, because fhandler_base::stat_fixup() does that for all devices with the major number 0.
- Example: find /dev -maxdepth 1 -inum 191 prints /dev/fd, /dev/stderr, /dev/stdin and /dev/stdout, although stat -c %i shows four other numbers. On Linux, d_ino and st_ino of them are equal.
- Fix: If the major number is DEV_VIRTFS_MAJOR, set d_ino to readdir_get_ino (cdev->name (), false), which asks for the real st_ino. Tried with a changed DLL, and the four numbers are right then.
- Run: `./run fhandler-dev/ino.c`
- Printed:

		BUG: 4 entries with a wrong d_ino, expected 0

## What else was checked

I checked every function of dev.cc with /dev on disk and without it, in a console and in a pty, and ran all seven bugs on Windows with the unchanged DLL; a DLL with tentative fixes passed the programs for all of them except ino.c and overflow.sh, which I didn't run with it (another program showed the right d_ino there). These suspicions were wrong: d_ino of console, conin, conout and consX, st_dev and st_ino of stat() against fstat(), O_TMPFILE in /dev, leaks in opendir(), and files named like ":ptym" entries. Seen, but not reported as bugs of this file: lstat() of /dev/disk returns st_ino 0 (probably fhandler/dev_disk.cc), and a successful readdir() on /dev can leave ENXIO in errno, which POSIX allows. Without a dev directory on disk, read() on a descriptor of /dev also returns 0 instead of EISDIR, which I left out because it hardly matters.
