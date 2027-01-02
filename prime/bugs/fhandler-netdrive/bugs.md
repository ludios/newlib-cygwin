# Bugs found in winsup/cygwin/fhandler/netdrive.cc

[README.md](../README.md) explains this.

## A failed opendir() of a netdrive directory leaves an open descriptor whose fhandler is freed

- Line 628, high, ran on Windows.
- Problem: fhandler_virtual::opendir() has already put the fhandler into the descriptor table when the listing fails. The error path frees only the DIR, and opendir() in dir.cc then deletes the fhandler, so the table keeps a pointer to freed memory. The next file that is opened gets the same memory under a second descriptor, so closing one closes both; the descriptor, the handle of \Device\Null and the dir_cache also leak each time.
- Example: opendir ("//tsclient") without a Remote Desktop session, or opendir() of any host name that resolves but can't be listed, fails with ENOENT as it should, but descriptor 3 stays open. After fd = open ("/proc/version", O_RDONLY), which returns 4, close (3) also closes that file, and read (4) fails with EBADF. Expected: no descriptor left, and read() works. Programs that close all descriptors from 3 up hit this, and fstat (3) before the next open() ended the test program.
- Fix: Collect the entries into a dir_cache first, and call fhandler_virtual::opendir() only if that worked. Or, on failure with fd < 0, close the fhandler and release `dir->__d_fd` from the table; in both cases, delete the dir_cache.
- Run: `T=60 ./run fhandler-netdrive/leak.c`
- Printed:

		BUG: the failed opendir() left descriptor 3 open / read(4) after that = -1 (Bad file descriptor), expected 16

## opendir("//") crashes if the descriptor table is full or the path is too long

- Line 627, medium, ran on Windows.
- Problem: fhandler_virtual::opendir() returns NULL with EMFILE, ENAMETOOLONG or ENOMEM. The next line writes to `dir->__handle` before the check for NULL. opendir() in dir.cc doesn't catch faults, so the program gets SIGSEGV.
- Example: Open /dev/null until open() fails with EMFILE, then call opendir ("//") or opendir ("//server"): signal 11, expected NULL with EMFILE (opendir ("/") does that). opendir() of "//localhost@aaa..." with 4094 or more characters crashes, too, instead of failing with ENAMETOOLONG.
- Fix: Return NULL if fhandler_virtual::opendir() returned NULL, before setting `dir->__handle`.
- Run: `T=60 ./run fhandler-netdrive/emfile.c`
- Printed:

		BUG: with a full descriptor table, opendir("//") ends the process with signal 11, expected NULL with EMFILE

## After a signal early in opendir("//"), the next opendir("//") hangs forever

- Line 502, medium, ran on Windows.
- Problem: If a signal handler is due, cygthread::detach() kills the thread that lists the network with TerminateThread(). In its first 0.1 s or so, that thread loads and initializes shell DLLs and holds their locks, which are then never released. The next opendir("//") in the process waits for such a lock: gdb shows its thread in RtlEnterCriticalSection, called from dtsh.dll during CoCreateInstance.
- Example: Install a handler for SIGALRM, let setitimer() send it 15 to 40 ms after the start of opendir ("//"), then call opendir ("//") again. The second call never returns (watched for 40 s) without another signal; expected about 3 s. Depending on the load, 9 of 75 or 14 of 15 processes hung.
- Fix: Don't kill thread_netdrive_wsd(). Replace its Sleep (3000) with a wait for an event that the caller sets when a signal arrives, and let the caller then wait until the thread has ended by itself.
- Run: `T=200 ./run fhandler-netdrive/interrupt_hang.c`
- Printed:

		BUG: after a signal 15 ms after the start of opendir("//"), the next opendir("//") didn't return within 25 s, expected about 3 s

## opendir("//") reports success with almost no entries if a signal interrupts it

- Line 550, medium, ran on Windows.
- Problem: create_thread_and_wait() returns 0 whenever the cache has an entry, and drops ndi.err. For "//" it always adds "wsl$" if the Plan 9 provider is there, which it is on the Windows 11 test machine although "//" lists nothing else. So EINTR and every error of the network search turn into a successful, nearly empty list.
- Example: Install a handler for SIGALRM, even with SA_RESTART, call alarm (1), then opendir ("//"). It returns a directory after 1.1 s with only wsl$, "." and "..", although the search for computers takes at least 3 s. Expected: go on searching, or NULL with EINTR.
- Fix: Return EINTR if ndi.err is EINTR, whatever the cache contains, and add "wsl$" only if the search wasn't interrupted.
- Run: `T=60 ./run fhandler-netdrive/interrupt.c`
- Printed:

		BUG: opendir("//") gave up searching for computers after 1.1 s, but reports success

## open() of a computer that doesn't exist succeeds instead of failing with ENOENT

- Line 712, medium, ran on Windows.
- Problem: fhandler_netdrive::open() never checks whether the host exists. path_conv has already found out that it doesn't, but only records that as invalid file attributes, without an error. So open() returns a descriptor of \Device\Null that looks like an empty file.
- Example: open ("//no-such-host", O_RDONLY) returns 3, while stat() of the same name fails with ENOENT. So "cat //no-such-host" prints nothing and exits with status 0. Expected: -1 with ENOENT.
- Fix: At the start of fhandler_netdrive::open(), fail with ENOENT if !pc.exists ().
- Run: `T=60 ./run fhandler-netdrive/nohost.c`
- Printed:

		BUG: stat("//no-such-host") = -1 (No such file or directory), open() = 3 (No error), expected -1 (No such file or directory)

## With the NFS client, opendir() of a server without visible shares fails with a stale error

- Line 550, low, ran on Windows with a changed DLL.
- Problem: thread_netdrive_wnet() never sets ndi->err to 0 when it succeeds, and the same ndi is used for up to three attempts. If the last attempt works but finds no shares, the error of an earlier one is returned. That is ENOENT after the NFS attempt, or even the internal marker RETRY_SMB (INT_MAX) as errno.
- Example: On a Windows with the NFS client, call opendir ("//192.168.1.5") or opendir ("//server.example.com") for an SMB server that has only hidden shares such as C$. It fails with ENOENT, or with errno 2147483647 if Windows picked the NFS provider. Expected: an empty directory, as without the NFS client.
- Fix: Set ndi.err to 0 before each new attempt in create_thread_and_wait().
- Printed:

		BUG: opendir("//localhost") = 0x0, errno 22 (Unknown error 2147483647), expected an empty directory. The changed DLL (nfs.patch) only pretends that the NFS provider exists or was chosen, as the VM has no NFS client; strerror() changed the printed 22.

## seekdir() to a position after "." or ".." makes readdir() return them again

- Line 680, low, ran on Windows.
- Problem: readdir() in dir.cc adds "." and ".." after the last entry, and counts them in the position. fhandler_netdrive::seekdir() clears the flags for both, then steps with its own readdir(), which stops at the last real entry. So positions after that can't be reached, and the two come again.
- Example: On opendir ("//localhost"), read to the end, then seekdir() to the telldir() value from after ".". readdir() returns ".", expected "..". After seekdir() to the end, it returns "." and ".." again, expected NULL.
- Fix: Call ::readdir (dir) in the loop, and stop when it returns NULL, as fhandler_disk_file::seekdir() does.
- Run: `T=60 ./run fhandler-netdrive/seekdir.c`
- Printed:

		BUG: //localhost: after seekdir(telldir()) at position 1, readdir() returns ., expected ..

## d_ino of the entries of "//" differs from the st_ino that stat() returns

- Line 653, low, ran on Windows. The list has it at winsup/cygwin/fhandler/process.cc:216, because [that file](../fhandler-process/bugs.md) has the same bug.
- Problem: hash_path_name (ino_t, const char `*)` also hashes the terminating NUL. Its helper sys_mbstouni() in local_includes/wchar.h assumes that sys_mbstowcs() doesn't count the NUL, but it does if the buffer size is unlimited. st_ino is hashed from the whole path without the NUL, so the two never match.
- Example: readdir() on "//" returns wsl$ with d_ino 0x4482109dd236221a, while stat ("//wsl$") returns st_ino 0xbb4c2cc30c9db766. Expected: the same number. Files on FAT32 disks show the same through dir.cc.
- Fix: In sys_mbstouni() in local_includes/wchar.h, don't count the terminating NUL in dst->Length.
- Also in: local_includes/wchar.h, dir.cc
- Run: `T=60 ./run fhandler-netdrive/dino.c`
- Printed:

		BUG: //wsl$: d_ino 4482109dd236221a, expected the st_ino bb4c2cc30c9db766

## read() from a descriptor of "//" or "//server" returns 0 instead of failing with EISDIR

- Line 712, low, ran on Windows.
- Problem: fhandler_virtual::read() fails with EISDIR only if diropen is set. fhandler_netdrive::open() never sets it, so read() reports the end of the file.
- Example: read() after open ("//localhost", O_RDONLY) returns 0, and "cat //localhost" prints nothing and exits with status 0. Expected: -1 with EISDIR, as for /tmp.
- Fix: Set diropen = true in fhandler_netdrive::open().
- Also in: fhandler/cygdrive.cc
- Run: `T=60 ./run fhandler-netdrive/read.c`
- Printed:

		BUG: read() from //localhost = 0 (No error), expected -1 (Is a directory)

## open("//server", O_RDWR) succeeds instead of failing with EISDIR

- Line 706, low, ran on Windows. The list has it at winsup/cygwin/fhandler/proc.cc:321, because [that file](../fhandler-proc/bugs.md) has the same bug.
- Problem: The check is flags & O_WRONLY. O_RDWR is 2 and doesn't contain the bit of O_WRONLY, which is 1, so only O_WRONLY is refused.
- Example: open ("//localhost", O_RDWR) returns a descriptor. Expected: -1 with EISDIR, as on Linux, and as Cygwin does for /tmp.
- Fix: Check (flags & O_ACCMODE) != O_RDONLY instead.
- Also in: fhandler/cygdrive.cc, fhandler/dev.cc, fhandler/dev_disk.cc, fhandler/proc.cc, fhandler/process.cc, fhandler/procnet.cc, fhandler/procsysvipc.cc, fhandler/registry.cc
- Run: `T=60 ./run fhandler-netdrive/rdwr.c`
- Printed:

		BUG: open("//localhost", O_RDWR) = 3 (No error), expected -1 (Is a directory)

## //TSCLIENT and //WSL$ don't exist, although //tsclient and //wsl$ do

- Line 567, low, ran on Windows.
- Problem: exists() compares the two special names with strcmp(). Windows ignores the case of computer names, and so does Cygwin for all others, such as //LOCALHOST. In upper case, the names go to GetAddrInfoW(), which can't resolve them.
- Example: stat ("//TSCLIENT") fails with ENOENT, while stat ("//tsclient") works. So "mkdir -p //TSCLIENT/c/foo" stops with "cannot create directory '//TSCLIENT': Read-only file system", while "mkdir -p //tsclient/c/foo" gets past the computer name.
- Fix: Use strcasecmp() for both comparisons.
- Run: `T=60 ./run fhandler-netdrive/case.sh`
- Printed:

		BUG: //tsclient exists, but //TSCLIENT doesn't (stat fails), expected both

## What else was checked

I checked every function of the file, its callers in dir.cc, path.cc and syscalls.cc, and cygthread::detach(); the file is the same as upstream's. Suspicions that turned out wrong: the stack buffer in readdir() can't overflow with names that a server can have, killing the WNet thread while it lists a share caused no hang in 50 tries, and dup() of such a descriptor works. I couldn't test real NFS, WebDAV or WSL servers or a network with other computers, so I don't know whether two drive letters for one WebDAV share list it twice. rewinddir() keeps the old list instead of reading it again as POSIX says, which I left out because a new search takes over 3 s and it may be on purpose.
