# Bugs found in winsup/cygwin/posix_ipc.cc

[README.md](../README.md) explains this.

## shm_open(), sem_open(), mq_open() and the unlink functions overflow the stack for an empty name

- Line 73, medium, ran on Windows.
- Problem: strchr (`"/\\"`, name[0]) also finds the terminating NUL, so check_path() accepts an empty name. It then reads name[1] and what follows, which is outside the string, and copies it up to the next NUL into a stack buffer that only has room for the empty name. Depending on what follows the string in memory, this crashes, corrupts the stack, or uses a random name.
- Example: static char name[3000]; memset (name + 1, 'A', 2000); shm_open (name, O_RDWR, 0600) crashes with SIGSEGV. Linux returns -1 with EINVAL. The other five functions crash, too. If zeros follow, the opening functions and mq_unlink() fail with ENOENT instead of EINVAL.
- Fix: Also test for the empty name: if (!name || !name[0] || !strchr (`"/\\"`, name[0])) fail with EINVAL.
- Run: `T=60 ./run posix_ipc/emptyname.c`
- Printed:

		BUG: shm_open(""), followed by other data, ended with signal 11 (Segmentation fault), expected Invalid argument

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

## What else was checked

I read all of posix_ipc.cc and the semaphore and message queue code it calls; the file is the same in the fork and in today's upstream, and every program except textmode.c also ran on Linux, where it prints only `\"ok\"`. Running programs refuted these suspicions: named semaphores not shared between Windows sessions, values lost after SIGKILL, a crash or exec(), failures when several processes create a semaphore at once, and EINTR from sem_close(). I left out bugs that only need a fix in thread.cc or fhandler/mqueue.cc, such as sem_timedwait() returning an errno value instead of -1, because the agents of those files have already shown them. Not settled: a process ended by Windows itself (TerminateProcess) probably doesn't save a semaphore's value, which I didn't test.
