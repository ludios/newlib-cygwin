# Bugs found in winsup/cygwin/posix_ipc.cc

[README.md](../README.md) explains this.

## exit() and sem_close() overwrite 24 bytes of an unrelated file after sem_open()'s descriptor is reused

- Line 506, high, ran on Windows.
- Problem: sem_open() keeps its file open as an ordinary descriptor of the program and only remembers the number. If the program closes all descriptors (as daemons do) or calls dup2() onto that number, another file gets it. At exit(), exec() or sem_close(), `_sem_close()` then locks that file, writes 24 bytes to its start, and closes the descriptor.
- Example: sem_open ("/x", O_CREAT, 0600, 1); close descriptors 3 to 63; fd = open ("data", O_CREAT|O_RDWR, 0600); write (fd, text, 36); exit (0). The first 24 bytes of "data" are then a struct sem_finfo. Expected, as on Linux: "data" contains the text. With sem_close() instead of exit(), fd is closed, too.
- Fix: Don't keep the file in the program's descriptor table: keep a private handle in the semaphore object. At least remember st_dev and st_ino, and in `_sem_close()` don't lock, write or close the descriptor if fstat() shows a different file.
- Run: `./run posix_ipc/fdreuse.c`
- Printed:

		BUG: after exit(), the file contains "\x01\x00\x00\x00\x00\x00\x00\x00y\x00\x0c|\x9e\xac\xb0\xc5\xa0\xaa\x07\x0e\x00\x00\x00\x00opqrstuvwxyz", expected "0123456789abcdefghijklmnopqrstuvwxyz"

## sem_post() gets lost if several processes close a named semaphore at the same time

- Line 502, high, ran on Windows.
- Problem: `_sem_close()` reads the semaphore's value first, and only then waits for the lock of the file to which it writes the value. If another process calls sem_post() and closes in between, the older value overwrites the newer one. Once nobody has the semaphore open, the next sem_open() starts with the wrong value, so sem_wait() can hang forever. The same happens at exit() without sem_close().
- Example: 4 processes have a semaphore with value 0 open. One calls sem_post(), and all call sem_close() at about the same time. The next sem_open() and sem_getvalue() should give 1, but gave 0 in 767 of 2000 rounds (with 2 processes: 121 of 2000). Linux never loses it.
- Fix: In `_sem_close()`, get only the descriptor first, take the lock, and then read the value with getinternal(). With a DLL changed like that, the program printed 0 lost of 2000 in three runs.
- Run: `T=60 ./run posix_ipc/lostpost.c`
- Printed:

		BUG: in 767 of 2000 rounds, the sem_post() was lost (0 other wrong values), expected 0

## sem_close() destroys a named semaphore that the process opened several times

- Line 473, high, ran on Windows.
- Problem: If a process opens the same named semaphore again, sem_open() returns the same pointer but counts nothing. The first sem_close() deletes the object, frees the sem_t and closes the descriptor, so all other users in the process work with freed memory. Threads that each open, use and close the same semaphore break each other at once.
- Example: 4 threads each loop over sem_open (name, 0), sem_timedwait(), sem_post() and sem_close(). After 4 or 5 rounds a call fails with EINVAL or EBADF. On Linux, 2000 rounds run without an error. In one thread, it is enough to call sem_open() twice, sem_close() once, and then sem_post().
- Fix: Count the opens in class semaphore (thread.cc): semaphore::open() increments the counter while it holds the list's lock. sem_close() only writes the value, deletes the object and closes the descriptor when the counter reaches 0.
- Run: `T=60 ./run posix_ipc/semthreads.c`
- Printed:

		BUG: 4 threads, 5 rounds in which each opens the semaphore that main() has open, too: sem_close() Invalid argument, expected no error

## shm_open(), sem_open(), mq_open() and the unlink functions overflow the stack for an empty name

- Line 73, medium, ran on Windows.
- Problem: strchr (`"/\\"`, name[0]) also finds the terminating NUL, so check_path() accepts an empty name. It then reads name[1] and what follows, which is outside the string, and copies it up to the next NUL into a stack buffer that only has room for the empty name. Depending on what follows the string in memory, this crashes, corrupts the stack, or uses a random name.
- Example: static char name[3000]; memset (name + 1, 'A', 2000); shm_open (name, O_RDWR, 0600) crashes with SIGSEGV. Linux returns -1 with EINVAL. The other five functions crash, too. If zeros follow, the opening functions and mq_unlink() fail with ENOENT instead of EINVAL.
- Fix: Also test for the empty name: if (!name || !name[0] || !strchr (`"/\\"`, name[0])) fail with EINVAL.
- Run: `T=60 ./run posix_ipc/emptyname.c`
- Printed:

		BUG: shm_open(""), followed by other data, ended with signal 11 (Segmentation fault), expected Invalid argument

## shm_open() and sem_open() follow symlinks in /dev/shm, and sem_open() can loop forever

- Line 151, medium, ran on Windows.
- Problem: Everybody can write to /dev/shm, but shm_open() and sem_open() open files there without O_NOFOLLOW. So another user can plant a symlink, and the victim's shm_open() truncates or changes the file it refers to. With a dangling symlink, sem_open (O_CREAT) alternates between EEXIST and ENOENT forever, with full CPU load, and not even SIGKILL ends the process.
- Example: ln -s FILE /dev/shm/x, then shm_open ("/x", O_CREAT|O_TRUNC|O_RDWR, 0600) empties FILE. ln -s /nonexistent /dev/shm/sem.x, then sem_open ("/x", O_CREAT, 0600, 1) never returns. Linux fails with ELOOP in both cases.
- Fix: Add O_NOFOLLOW to the open() in shm_open() and to both open() calls in sem_open(). Then sem_open() fails with ELOOP instead of trying again.
- Run: `T=60 ./run posix_ipc/symlink.c`
- Printed:

		BUG: shm_open() of a symlink returned 4 (No error), and the file it refers to has 0 bytes, expected -1, ELOOP and 9

## sem_open() ignores the umask, so others can write to the semaphore's file

- Line 424, medium, ran on Windows.
- Problem: sem_open() creates the file with open(), which applies the umask, but then calls fchmod() with the unchanged mode to remove the x bit. So the file gets permissions that the umask forbids, and other users can open and change the semaphore.
- Example: umask (077); sem_open ("/x", O_CREAT|O_EXCL, 0666, 1); /dev/shm/sem.x has mode 0666. On Linux it has 0600, and Linux's manual page says that the umask applies. shm_open() and mq_open() get it right.
- Fix: Call fchmod (fd, mode & ~cygheap->umask), or take st_mode from fstat() and only remove S_IXUSR.
- Run: `./run posix_ipc/umask.c`
- Printed:

		BUG: umask 077, mode 0666: sem_open() made a file with mode 0666, expected 0600

## sem_open() and shm_open() reject names without a leading slash, and the longest names

- Line 73, medium, ran on Windows.
- Problem: check_path() applies the rules of mq_open() to all three kinds of objects, although its comment says that the rules are the same as on Linux. glibc's sem_open() and shm_open() don't need the leading slash. The length check also counts the slash, so the longest allowed name is one byte too short. Commit 5b380b1ca671 (2021) added the slash rule to follow Linux's manual pages; before it, names without a slash worked.
- Example: sem_open ("name", O_CREAT, 0600, 1) and shm_open ("name", O_CREAT|O_RDWR, 0600) fail with EINVAL, but succeed on Linux. A slash and 251 characters for sem_open(), or 255 for shm_open(), fail with ENAMETOOLONG, but succeed on Linux.
- Fix: Require the leading slash only for message queues; for the others, skip it if it is there. Compare the length without the slash.
- Run: `./run posix_ipc/names.c`
- Printed:

		BUG: sem_open() of "wb-names", without a slash, failed with Invalid argument, expected it to succeed

## shm_open() fails with EINVAL if O_CLOEXEC, O_NOFOLLOW or O_NONBLOCK is given

- Line 144, medium, ran on Windows.
- Problem: shm_open() rejects all flags except the access mode, O_CREAT, O_EXCL and O_TRUNC. Linux passes the others on to open(). O_CLOEXEC is what shm_open() sets anyway, and FreeBSD accepts it, too, so programs that pass it fail only on Cygwin.
- Example: shm_open ("/x", O_RDWR|O_CREAT|O_EXCL|O_CLOEXEC, 0600) returns -1 with EINVAL. On Linux, it returns a descriptor.
- Fix: Add O_CLOEXEC, O_NOFOLLOW and O_NONBLOCK to the allowed flags.
- Run: `./run posix_ipc/flags.c`
- Printed:

		BUG: shm_open() with O_CLOEXEC returned -1 (Invalid argument), expected a descriptor

## After mq_open() with an invalid attr pointer, all other threads hang in open() and close()

- Line 198, medium, ran on Windows.
- Problem: mq_open() holds the lock of the descriptor table (cygheap_fdnew) while fhandler_mqueue::mq_open() reads the program's struct mq_attr. If that faults, `__except` returns EFAULT without running the destructor, so the lock is never released. Any other thread that opens or closes a descriptor then waits forever. The half-made queue file stays open without sharing, too.
- Example: mq_open ("/x", O_CREAT|O_RDWR, 0600, (struct mq_attr `*)` 16), or a call that forgets the last argument, returns -1 with EFAULT. Then open ("/dev/null", O_RDONLY) in another thread never returns. On Linux, it succeeds.
- Fix: Copy `*attr` to a local struct mq_attr before cygheap_fdnew takes the lock, and pass the copy on.
- Run: `./run posix_ipc/mqattr.c`
- Printed:

		BUG: after that, open() in another thread still waits after 5 s, expected it to succeed

## mq_open("/.") and mq_open("/..") treat a directory as a queue and change its permissions

- Line 202, low, ran on Windows.
- Problem: check_path() accepts the names "/." and "/..", for which build_fh_name() returns an fhandler of another class. mq_open() casts it to fhandler_mqueue without checking is_mqueue(), so it writes to members that the object doesn't have. With O_CREAT, it also adds a stream to the directory /dev/mqueue or /dev, and sets the directory's permissions to the mode of the queue.
- Example: mq_open ("/.", O_CREAT|O_RDWR, 0600, NULL) returns a descriptor, and /dev/mqueue changes from mode 1777 to 0600 if the user may change it, so other users can't use message queues anymore. Linux returns -1 with EACCES.
- Fix: After build_fh_name(), check fh->is_mqueue(), and if it is NULL, fail with EACCES and delete fh.
- Run: `./run posix_ipc/mqdot.c`
- Printed:

		BUG: before, /dev/mqueue had mode 1777, and now 0600, expected no change

## sem_open() reads and writes its file in text mode, if that is the default

- Line 404, low, ran on Windows.
- Problem: sem_open() opens the file without O_BINARY. In a program linked with textmode.o, or on a text mode mount, each byte 0x0a in the value, the hash or the random LUID becomes two bytes in the file. The next sem_open() then reads fewer than 24 bytes and fails, without setting errno.
- Example: With `_fmode` = O_TEXT: sem_open ("/x", O_CREAT, 0600, 10), sem_close(), then sem_open ("/x", 0) returns SEM_FAILED with errno 0. Expected: it opens the semaphore with value 10.
- Fix: Add O_BINARY to both open() calls in sem_open().
- Run: `./run posix_ipc/textmode.c`
- Printed:

		BUG: with _fmode = O_TEXT, 1 of 20 semaphores can't be opened again, expected 0

## What else was checked

I read all of posix_ipc.cc and the semaphore and message queue code it calls; the file is the same in the fork and in today's upstream, and every program except textmode.c also ran on Linux, where it prints only `\"ok\"`. Running programs refuted these suspicions: named semaphores not shared between Windows sessions, values lost after SIGKILL, a crash or exec(), failures when several processes create a semaphore at once, and EINTR from sem_close(). I left out bugs that only need a fix in thread.cc or fhandler/mqueue.cc, such as sem_timedwait() returning an errno value instead of -1, because the agents of those files have already shown them. Not settled: a process ended by Windows itself (TerminateProcess) probably doesn't save a semaphore's value, which I didn't test.
