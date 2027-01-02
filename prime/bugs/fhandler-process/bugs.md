# Bugs found in winsup/cygwin/fhandler/process.cc

[README.md](../README.md) explains this.

## Reading /proc/PID/status of a program with a long name corrupts the DLL's heap

- Line 1317, high, ran on Windows.
- Problem: format_process_status() allocates strlen(cmd) + 320 bytes, but its text needs about 345 plus the name. For names of about 24 to 48 characters, the heap's rounding doesn't hide that, so up to 30 bytes are written over the header of the next block. The reader then can't fork or exec any more, and freeing that block uses a wrong size.
- Example: bash starts a program with a 47-character name, then runs `while read a b; do :; done < /proc/$!/status`. After that, every fork() of this bash fails with "died unexpectedly ... 0xC0000142". Expected: it goes on working, as it does with a short name.
- Fix: Allocate strlen (cmd) + 512 or more, as the longest possible text without the name has about 500 bytes. With a larger buffer, both programs work.
- Run: `./run fhandler-process/status_overflow.c`
- Printed:

		BUG: status of the child without reading: 0, with it: 0x7f00, expected 0

## stat ("/proc/PID/fd/N/x") frees a buffer twice if N isn't a directory

- Line 417, high, ran on Windows.
- Problem: In the ENOTDIR case, format_process_fd() frees destbuf, which is the filebuf of the fhandler, but doesn't set it to NULL. The destructor of the fhandler frees it again. Then the free list points to itself, and all later allocations of that size in the DLL get the same block.
- Example: stat ("/proc/PPID/fd/20/x"), where descriptor 20 of the parent is /dev/null, returns ENOTDIR as it should. But then the name of the next opened file reads as "", and the process hangs for good; not even SIGKILL seemed to end it. Expected: only ENOTDIR.
- Fix: Set destbuf = NULL after the cfree() in the ENOTDIR case, and for safety also after the one at line 388. With that, the program works.
- Run: `./run fhandler-process/fd_trailing.c`
- Printed:

		BUG: status of the child without stat(): 0, with it: 0xffffffff, expected 0 (after "the child hangs")

## readlink ("/proc/PID/cwd") overflows the stack if the directory's path exceeds 4095 bytes

- Line 517, high, ran on Windows. The list has it at winsup/cygwin/path.cc:3683, because [that file](../path/bugs.md) has the same bug.
- Problem: The links cwd, exe, root and fd/N can be up to 32 kB long, but symlink_info::set() in path.cc (line 3681) copies them with strcpy() into contents[4096] on the stack of path_conv::check(). That overwrites return addresses with characters of the path. As /proc/PID belongs to other processes, too, one user can do this to another one, e.g. an administrator who runs `ls -l /proc/*/cwd`.
- Example: Create and enter nested directories until the path has 6034 characters, then call readlink ("/proc/self/cwd", ...). The process loops forever in the exception handler (gdb shows return addresses of 0x6464646464646464, the letters of the path). Expected, as on Linux: -1 with ENAMETOOLONG.
- Fix: In symlink_info::set() in path.cc, if the path is longer than SYMLINK_MAX, set the error ENAMETOOLONG and return 0 instead of copying. With that, readlink() fails as on Linux.
- Also in: path.cc
- Run: `./run fhandler-process/long_cwd.c`
- Printed:

		BUG: readlink() hangs, expected ENAMETOOLONG

## Reading /proc/PID/maps hangs, unkillably, while a debugger has stopped PID

- Line 648, medium, ran on Windows.
- Problem: RtlQueryProcessDebugInformation() runs a thread in the target process and waits for it without a limit. If a debugger has stopped the target, that thread doesn't run. The reader then ignores SIGINT, SIGTERM and even SIGKILL, and all later readers of the same file wait for its mutex.
- Example: In gdb, attach to a process, then run `shell cat /proc/PID/maps`. It hangs until gdb continues or detaches. Expected: it prints the map, as on Linux.
- Fix: In the constructor of heap_info, return early if the target is being debugged (NtQueryInformationProcess() with ProcessDebugPort). Only the "[win heap N]" labels are then missing.
- Run: `T=60 ./run fhandler-process/maps_debugged.sh`
- Printed:

		BUG: cat has read 0 bytes of /proc/1806/maps after 10 s, not even SIGKILL ends it

## /proc/PID/stat shows an RSS that is 16 times too large

- Line 1235, medium, ran on Windows.
- Problem: Field 24 (rss) counts Windows pages of 4 kB, but a page in Cygwin has 64 kB, as getpagesize() and sysconf (`_SC_PAGESIZE`) say. Programs multiply the two, so they get 16 times the real size. statm and status are right, because get_mem_values() converts the numbers.
- Example: A program reads rss from /proc/self/stat and multiplies it by getpagesize(): 1528 pages = 97792 kB. Expected: about 96 pages = 6144 kB, as in /proc/self/statm.
- Fix: Divide WorkingSetSize by wincap.allocation_granularity () instead of wincap.page_size (). (Tried.)
- Run: `./run fhandler-process/rss.c`
- Printed:

		BUG: RSS in /proc/self/stat: 1528 pages = 97792 kB, expected about 96 pages = 6144 kB, as in statm; status: 6208 kB

## /proc/PID/stat and status show new, running processes as zombies with 0 threads

- Line 1544, medium, ran on Windows.
- Problem: get_process_state() keeps its list of all processes for 20 ms. A process that isn't in the list counts as a zombie, even if it only started after the list was made, or got a new Windows process by exec. fork() copies the list, so a new child can even see itself as a zombie.
- Example: A program reads any /proc/PID/stat, calls fork(), and reads /proc/CHILD/stat at once. In 32 of 50 tries, the state is 'Z' and num_threads is 0. Expected: 'R' or 'S'.
- Fix: If the process isn't in the saved list, get a new list and look again before returning 'Z'. (Tried.)
- Run: `T=40 ./run fhandler-process/newborn_zombie.c`
- Printed:

		BUG: 32 of 50 new children, which were running, had the state 'Z' and 0 threads, and 32 read 'Z' as their own state, expected 'R' or 'S'

## cutime and cstime in /proc/PID/stat are the process's own times, not its children's

- Line 1251, medium, ran on Windows.
- Problem: format_process_stat() prints utime and stime twice, the second time as fields 16 and 17. The user's guide says that these are the times of the children that were waited for. Field 11 (cminflt) is a copy of the process's own number in the same way.
- Example: A process waits for a child that used about 0.4 s of CPU time: cutime is 0. A process without children that used 0.5 s has a cutime of 0.5 s. Expected: 0.4 s and 0, as from times() and on Linux.
- Fix: Print the times and the page faults from p->rusage_children, which is in the shared memory of each process, for fields 11, 16 and 17.
- Run: `./run fhandler-process/children_times.c`
- Printed:

		BUG: in a process without children: /proc/self/stat: utime 0.5 s, cutime 0.5 s; expected as from times(): 0.5 s, 0.0 s

## The start time in /proc/PID/stat changes, and utime restarts at 0, after exec

- Line 1231, medium, ran on Windows.
- Problem: Fields 22, 14 and 15 come from the current Windows process, but each exec makes a new one. Programs remember the PID and the start time to notice that a PID was reused, so they take a process that has called exec for another one. The time of the directory /proc/PID stays right, because it uses p->start_time.
- Example: A process reads field 22 of /proc/self/stat, calls execl(), and reads it again: 3204.10 s, then 3205.34 s after boot, and utime drops from 0.20 s to 0. Expected: the same start time, and a utime that isn't smaller, as on Linux.
- Fix: Keep the creation time of the first Windows process, and the CPU time used before exec, in `_pinfo`, pass them on at exec, and print them here.
- Run: `./run fhandler-process/exec_start.c`
- Printed:

		BUG: start time of PID 704 before exec: 3204.10 s after boot, after: 3205.34, expected no change; utime: 0.20 s before, 0.00 s after

## Symlinks below /proc/PID/fd/N/ fail with ENOENT

- Line 426, medium, ran on Windows. The list has it at winsup/cygwin/path.cc:855, because [that file](../path/bugs.md) has the same bug.
- Problem: If descriptor N is a directory, format_process_fd() returns the real path, and path_conv::check() in path.cc (line 854) copies it over path_copy. But `tail` and `path_end` still point to the end of the old path. So when it finds a symlink below the directory, it puts the new path together wrongly.
- Example: fd = open ("/tmp/fd_symlink_directory", O_RDONLY), then stat ("/proc/self/fd/3/link"), where link points to an existing file there: -1, ENOENT. Expected: 0. Regular files in the same directory work.
- Fix: In path.cc, before `goto retry_fs_via_processfd`, write `tail = path_end = stpcpy (path_copy, fh->get_filebuf ());`. (Tried.)
- Also in: path.cc
- Run: `./run fhandler-process/fd_symlink.c`
- Printed:

		BUG: stat ("/proc/self/fd/3/link") = -1, No such file or directory, expected 0

## /proc/PID/exe leads to the wrong file if "foo" exists beside "foo.exe"

- Line 560, medium, ran on Windows.
- Problem: format_process_exename() always cuts off ".exe". If there is also a file or directory with the shorter name, the link leads to that one. This is usual with libtool, which puts a script "foo" beside "foo.exe".
- Example: /tmp/foo is a shell script, /tmp/foo.exe a program. When foo.exe opens /proc/self/exe, it reads "#!/bin/sh". Expected: its own file, as on Linux and as the user's guide says.
- Fix: For the link "exe", keep ".exe" if a file with the shorter name exists, or always.
- Run: `./run fhandler-process/exe_link.c`
- Printed:

		BUG: /proc/self/exe -> /tmp/foo, a file that begins with '#!/bin/sh', expected /tmp/foo.exe

## open() of /proc/PID with O_RDWR, or of /proc/PID/fd for writing, succeeds

- Line 271, low, ran on Windows. The list has it at winsup/cygwin/fhandler/proc.cc:321, because [that file](../fhandler-proc/bugs.md) has the same bug.
- Problem: fhandler_process::open() only tests `flags & O_WRONLY`, which doesn't match O_RDWR. For the fd directory, it doesn't test the flags at all. So programs that use EISDIR to recognize a directory get a descriptor instead.
- Example: open ("/proc/self/", O_RDWR), open ("/proc/self/fd", O_RDWR) and open ("/proc/self/fd", O_WRONLY) succeed. Expected: -1 with EISDIR.
- Fix: Test `(flags & O_ACCMODE) != O_RDONLY`, and do it for the fd directory, too, before `diropen = true`.
- Also in: fhandler/proc.cc, fhandler/procnet.cc, fhandler/procsysvipc.cc, fhandler/registry.cc, fhandler/cygdrive.cc, fhandler/dev_disk.cc
- Run: `./run fhandler-process/open_flags.c`
- Printed:

		BUG: open ("/proc/self/fd", O_WRONLY): No error, expected Is a directory

## Files in /proc/PID look empty if opened with O_RDONLY | O_APPEND

- Line 312, low, ran on Windows. The list has it at winsup/cygwin/fhandler/proc.cc:391, because [that file](../fhandler-proc/bugs.md) has the same bug.
- Problem: With O_APPEND, open() sets the position to the end of the file. O_APPEND must only affect writing, and reading starts at 0.
- Example: read (open ("/proc/self/stat", O_RDONLY | O_APPEND), buf, 1000) returns 0. Expected: the whole line, about 150 bytes, as on Linux.
- Fix: Always set position = 0.
- Also in: fhandler/proc.cc, fhandler/procnet.cc, fhandler/registry.cc
- Run: `./run fhandler-process/open_flags.c`
- Printed:

		BUG: read 0 bytes of /proc/self/stat with O_RDONLY | O_APPEND, expected about 150

## /proc/PID/uid, gid and status print IDs from 2147483648 on as negative numbers

- Line 444, low, ran on Windows.
- Problem: uid_t and gid_t are unsigned, but are printed with %d. The user's guide says that users of the first trusted domain have such IDs, e.g. 2147484882.
- Example: With the uid 2147484882, `cat /proc/self/uid` prints -2147482414, and so does the Uid: line of status. Expected: 2147484882, as `id -u` prints.
- Fix: Use %u for uid and gid in format_process_uid(), format_process_gid() and format_process_status().
- Run: `T=40 ./run fhandler-process/high_uid.sh`
- Printed:

		BUG: id -u: 2147484882, /proc/self/uid: -2147482414, status: -2147482414 -2147482414 -2147482414 -2147482414, expected the same

## /proc/PID/cmdline and environ print made-up text instead of an empty string or nothing

- Line 540, low, ran on Windows.
- Problem: Both functions take a buffer that begins with a NUL byte, or that doesn't exist, for an error. So if argv[0] is "", cmdline contains only the program's path, and all arguments are missing. A zombie's cmdline is `"<defunct>"`, although the user's guide says that reading returns 0 characters, and so is the environ of a process with an empty environment.
- Example: execl ("/proc/self/exe", "", "10", NULL), then read its cmdline: "/test/cmdline_text". Expected, as on Linux: "\0" "10\0".
- Fix: In both functions, only use the replacement if the process is alive and destbuf is NULL because of an error. Return 0 bytes for a zombie and for an empty environment.
- Run: `./run fhandler-process/cmdline_text.c`
- Printed:

		BUG: cmdline of a process with an empty argv[0]: "/test/cmdline_text", expected "\010\0"

## Reading /proc/PID/mounts or mountinfo overwrites what getmntent() has returned

- Line 1439, low, ran on Windows.
- Problem: format_process_mountstuff() uses mount_info::getmntent(), which writes into the same buffers of the thread as the public getmntent(). It saves `drivemappings`, but not these buffers. So the entry that the program is still using changes.
- Example: m = getmntent (f); then open and read /proc/self/mounts: m->mnt_dir changes from /usr/bin to /cygdrive/f. Expected: no change until the next getmntent().
- Fix: Let the internal getmntent functions in mount.cc fill buffers that the caller passes, or save and restore mntbuf and its strings here, as with drivemappings.
- Run: `./run fhandler-process/mntent_buf.c`
- Printed:

		BUG: mnt_dir is /cygdrive/f, expected /usr/bin

## /proc/PID/status of a Windows program shows the reader's own signal masks

- Line 1312, low, ran on Windows.
- Problem: For a process that isn't a Cygwin program, `_pinfo::siginfo()` in pinfo.cc returns the masks of the calling process. So SigPnd, SigBlk and SigIgn belong to whoever reads the file.
- Example: A program starts ping.exe, ignores SIGUSR1 and SIGPIPE itself, and reads /proc/PID/status of ping.exe: SigIgn changes from 0 to 0x20001000. Expected: no change.
- Fix: In `_pinfo::siginfo()` in pinfo.cc, leave the masks at 0 if the process has the state PID_NOTCYGWIN.
- Also in: pinfo.cc
- Run: `./run fhandler-process/native_sig.c`
- Printed:

		BUG: SigIgn of ping.exe: 0, and after this process has ignored two signals itself: 0x20001000, expected no change

## readdir() in /proc/PID returns a d_ino that isn't the st_ino of the file

- Line 216, low, ran on Windows.
- Problem: The cause is hash_path_name (ino_t, const char `*)` in path.cc (line 3767): since commit d097a96e6e53, it also hashes the NUL at the end of the name, because sys_mbstouni() in wchar.h counts it. lstat() hashes the same path without it. This affects all directories whose inode numbers are made from names, also /proc itself.
- Example: opendir ("/proc/self"), readdir(), and lstat() of each entry: d_ino and st_ino differ for all 21 entries. Expected: they are the same, as on Linux.
- Fix: In sys_mbstouni() in local_includes/wchar.h, whose only caller is hash_path_name(), don't count the trailing NUL in Length.
- Also in: path.cc, local_includes/wchar.h, fhandler/proc.cc
- Run: `./run fhandler-process/d_ino.c`
- Printed:

		BUG: 21 of 21 entries of /proc/self have a d_ino that isn't their st_ino, expected 0

## rewinddir() on /proc/PID/fd doesn't show descriptors that were opened since

- Line 204, low, ran on Windows. The list has it at winsup/cygwin/fhandler/virtual.cc:113, because [that file](../fhandler-virtual/bugs.md) has the same bug.
- Problem: The list of descriptors is only made in opendir(). fhandler_virtual::rewinddir() just resets the position, so the old list is read again. POSIX says that rewinddir() shows the current state of the directory, as a new opendir() would.
- Example: opendir ("/proc/self/fd"), read it, open a file, rewinddir(), read it again: the new descriptor is missing, and a closed one would still be there. Expected: the current descriptors, as on Linux.
- Fix: Add fhandler_process::rewinddir(), which calls fill_filebuf() for the fd directory, then fhandler_virtual::rewinddir().
- Run: `./run fhandler-process/rewind_fd.c`
- Printed:

		BUG: new descriptor 4 found after rewinddir(): 0, after a new opendir(): 1, expected 1, 1

## /proc/PID/status and stat show 0 threads for a stopped process

- Line 1284, low, ran on Windows.
- Problem: For a process with the state PID_STOPPED, get_process_state() isn't called. But that function is also what counts the threads, so num_threads stays 0.
- Example: Send SIGSTOP to a process and read its status: "Threads: 0", while it was 4 before. Expected: at least 1, as on Linux.
- Fix: Call get_process_state() for stopped processes, too, and set the state to 'T' afterwards, both here and in format_process_stat() (line 1157).
- Run: `./run fhandler-process/stopped_threads.c`
- Printed:

		BUG: Threads in /proc/1480/status: 4, and after SIGSTOP: 0, expected at least 1

## lseek() on the directory /proc/PID fails without setting errno

- Line 361, low, ran on Windows. The list has it at winsup/cygwin/fhandler/virtual.cc:130, because [that file](../fhandler-virtual/bugs.md) has the same bug.
- Problem: fhandler_virtual::lseek() calls fill_filebuf(), which returns false for a directory because that has no format function, but sets no errno. So lseek() returns -1, and errno keeps its old value, e.g. 0.
- Example: lseek (open ("/proc/self", O_RDONLY | O_DIRECTORY), 0, SEEK_SET) returns -1 with errno 0. Expected: 0, as on Linux.
- Fix: In fhandler_virtual::lseek(), don't call fill_filebuf() if diropen is set, and just set the position.
- Also in: fhandler/proc.cc, fhandler/procnet.cc, fhandler/procsysvipc.cc
- Run: `./run fhandler-process/lseek_dir.c`
- Printed:

		BUG: lseek = -1, errno = 0, expected 0, 0

## What else was checked

I read all of process.cc and the parts of pinfo.cc, path.cc, mount.cc, cygheap.cc, virtual.cc and dir.cc that it uses; the file is the same as upstream's main of today, and a DLL with small fixes confirmed the causes of the three memory bugs, the RSS, the new "zombies" and the symlinks below fd/N. These suspicions were wrong: the too small line length in format_process_maps() never overflows, because the heap rounds these sizes up by 2 kB; 100 reads of each file leak nothing in the reader or the target; and reading maps does no harm to processes that are starting, or that use their heap all the time. The upper-case hex digits in maps and the current instead of the initial environment are documented, and I left out the parent IDs in mountinfo (each mount names itself) and the constant tpgid of -1 as stubs. Not settled: /proc/PID/mounts for a process of another user, which I only read, and a test program of mine once ended without a message at open() or lseek() on the directory /proc/registry/HKEY_CURRENT_USER, which is for the agent of registry.cc.
