# Bugs found in winsup/cygwin/aio.cc

[README.md](../README.md) explains this.

## Queued AIOs are finished twice: double notifications, results reported before the data is there

- Line 453, high, ran on Windows.
- Problem: When all 8 slots are busy, an AIO is started by aioworker() instead. After asyncread()/asyncwrite() has started the I/O, aiowaiter() finishes the AIO, but the worker goes on using pread()'s return value, which is the number of bytes if the I/O is already done, or an old number if the struct aiocb was used before. So the worker also marks the AIO as done and notifies again (540), sometimes before the data is there; the double count also frees the block of a lio_listio() list too early, while other AIOs still use it. In the other order, line 439 overwrites the finished result with 0.
- Example: lio_listio (LIO_NOWAIT) with 32 reads of a file and SIGEV_THREAD: most of them notify twice, and the list's own notification comes while AIOs are still in progress; expected once each, and the list's after all are done. With 32 reused struct aiocbs and O_DIRECT (stale.c), aio_error() = 0 and aio_return() = 4194304 although the buffer isn't filled yet.
- Fix: Keep the return value of asyncread()/asyncwrite() in a local variable in aioworker(), and if it isn't -1, just continue: aiowaiter() finishes every AIO that was started. With this change in the DLL, twice.c, stale.c and lost.c printed ok.
- Run: `./run aio/twice.c`
- Printed:

		BUG: of 1600 AIOs, 1184 notified twice, 0 never, expected 0 and 0 (with argument 1 also: BUG: of 50 lists, 0 didn't notify, 0 did so more than once, 50 too early; stale.c: BUG: 87 of 320 reads were reported as done before their data was there; lost.c, rarely: BUG: 1 of 303968 reads had a wrong aio_return(), such as 0, expected 4096)

## aio_suspend() and lio_listio(LIO_WAIT) don't wait for the AIOs

- Line 781, high, ran on Windows.
- Problem: aiosuspend() only looks at AIOs whose aio_liocb is set, which only lio_listio() with LIO_NOWAIT and a sigevent does. For all others it returns at once, as if everything were done. For AIOs of such a list, it waits with sigtimedwait() for their own signals instead of for their end, so with SIGEV_NONE or SIGEV_THREAD it waits forever, or until the timeout, and with SIGEV_SIGNAL it takes the signal away from the handler.
- Example: aio_read (&cb); aio_suspend (list, 1, NULL); aio_error (&cb) gives EINPROGRESS, expected 0. The same after lio_listio (LIO_WAIT, ...). After lio_listio (LIO_NOWAIT, l, 1, &sig) with SIGEV_NONE in the struct aiocb, aio_suspend() never returns (suspendlio.c).
- Fix: Drop the aio_liocb condition, and wait for an event or condition variable that is signalled whenever an AIO is finished or cancelled, interruptible by signals, instead of sigtimedwait(). lio_listio() must then also handle the return value -1, which it would use as an index (996).
- Run: `./run aio/suspend.c`
- Printed:

		BUG: aio_suspend() without a timeout = 0, then aio_error() = 119 (Operation now in progress), expected 0 / BUG: lio_listio (LIO_WAIT) = 0, then aio_error() = 119 (Operation now in progress), expected 0 / suspendlio.c: BUG: aio_suspend() still waits after 10 s: Alarm clock

## A finished struct aiocb is still used: crash or hang if freed, EAGAIN if reused

- Line 236, high, ran on Windows.
- Problem: aiowaiter() sets aio_errno to the result first, and only then notifies, reads aio_sigevent and aio_liocb, and releases the slot. A program that sees aio_error() = 0 or gets the signal may already free or reuse the memory. Then the thread reads garbage and can fault in a loop, so no AIO ever finishes again, or a new aio_read() with the same struct aiocb fails with EAGAIN because the slot still belongs to the old one.
- Example: A SIGEV_SIGNAL handler that calls aio_return() and then overwrites the struct aiocb: the process hangs (gdb: the thread "aio" faults in aionotify(), aio.cc:178). A handler that starts the next aio_read() with the same struct aiocb, or a loop that polls aio_error() (rearm.c): EAGAIN, expected success.
- Fix: In aiowaiter() and aioworker(), copy aio_sigevent and aio_liocb and release the slot first, then set aio_rbytes and, as the last access, aio_errno, and only then notify with the copies.
- Run: `./run aio/uaf.c`
- Printed:

		BUG: child hangs (rearm.c: BUG: in the handler: 200 signals, aio_read() failed 10708 times, last errno 11 (Resource temporarily unavailable), expected 0 failures / BUG: after polling: aio_read() failed with EAGAIN 782 times of 20000, expected 0)

## aio_read() on a pipe or socket counts as finished while it still waits for data

- Line 498, high, ran on Windows.
- Problem: For descriptors without pread(), the worker sets aio_errno to 0 before it calls the blocking read() or write(). So aio_error() says that the AIO is done, and aio_return() gives -1 with errno 0. The program may then reuse or free the buffer, which the worker fills later. For devices and /proc files that can seek, aio_error() returns ESPIPE during the operation (458).
- Example: aio_read() on an empty pipe, then aio_error() after 1 s: 0, expected EINPROGRESS. After a later write() to the pipe, the data still arrives in the buffer.
- Fix: Keep the error of asyncread()/asyncwrite() in a local variable, and leave aio_errno at EINPROGRESS until the synchronous read() or write() is done.
- Run: `./run aio/pipe.c`
- Printed:

		BUG: aio_read() on an empty pipe: aio_error() = 0, aio_return() = -1, errno 0, expected 119 (EINPROGRESS)

## SIGEV_THREAD never calls the function if sigev_signo is 0

- Line 685, high, ran on Windows.
- Problem: aio_read() and aio_write() (875) turn every sigevent whose sigev_signo is 0 into SIGEV_NONE. But sigev_signo has no meaning for SIGEV_THREAD, and programs normally leave it at 0. So the notification never comes, and a program that waits for it hangs.
- Example: aio_write() with sigev_notify = SIGEV_THREAD, sigev_notify_function = f and the rest zeroed: f is never called, expected one call.
- Fix: Only do this if sigev_notify is SIGEV_SIGNAL (which is 0, so a zeroed sigevent still doesn't signal). Tried in a changed DLL: thread0.c printed ok.
- Run: `./run aio/thread0.c`
- Printed:

		BUG: SIGEV_THREAD with sigev_signo = 0: aio_error() = 0, aio_return() = 100, function called with 0, expected 7

## aio_write() with O_APPEND overwrites the file at aio_offset instead of appending

- Line 315, high, ran on Windows.
- Problem: POSIX says that aio_write() appends if O_APPEND is set, whatever aio_offset is, and glibc does so. asyncwrite() always uses pwrite() at aio_offset, and Cygwin's pwrite() ignores O_APPEND. aio_offset is usually 0 for such files, so each write destroys the beginning of the file.
- Example: A file contains "first,"; open it with O_APPEND, then aio_write() "second," and "third" with aio_offset = 0: the file contains "thirdd,", expected "first,second,third".
- Fix: If the descriptor has O_APPEND, queue the AIO and let the worker use write() instead of pwrite(), in the order of the calls.
- Run: `./run aio/append.c`
- Printed:

		BUG: the file contains "thirdd,", expected "first,second,third"

## aio_read() or aio_write() after lio_listio() changes freed memory through an old aio_liocb

- Line 197, high, ran on Windows.
- Problem: When a list is done, its struct `__liocb` is freed, but only the struct aiocb that finished last gets aio_liocb = NULL. aio_read() and aio_write() don't reset aio_liocb. So if the program uses one of the others again, aionotify() decrements a counter in freed memory, and if it finds a 1 there, it uses the block as a list and frees it again. For the same reason, a struct aiocb that wasn't zeroed before makes aiowaiter() crash (garbage.c), unlike with glibc.
- Example: lio_listio (LIO_NOWAIT) with two reads and a sigevent, wait for its signal, malloc() some 16-byte blocks, then aio_read() with each of the two struct aiocbs: an int in one of the blocks changes from 1000 to 999, expected no change.
- Fix: Let aio_read() and aio_write() set aio_liocb to NULL, and lio_listio() call an internal function that takes the list as an argument.
- Run: `./run aio/liststale.c`
- Printed:

		BUG: aio_read() changed my malloc()ed memory: 999, expected 1000 (garbage.c: BUG: child: status 0xb, expected 0)

## lio_listio(LIO_NOWAIT) keeps a pointer to the caller's sigevent, which may be gone later

- Line 933, high, ran on Windows.
- Problem: The list stores the pointer sig, and aionotify() reads it after the last AIO is done. Programs often have that struct sigevent on the stack of a function that has returned by then. So the notification gets lost, or a wrong signal is sent, or a wrong function address is called. glibc copies the struct.
- Example: A function with a local struct sigevent (SIGUSR1, value 42) calls lio_listio (LIO_NOWAIT, ...) for a read from a pipe, and returns; other functions run; then the data arrives: no signal, expected SIGUSR1 with the value 42.
- Fix: Store a copy of `*sig` in the allocated block. struct `__liocb` is in the public aio.h, but only the DLL allocates it, so it can grow.
- Run: `./run aio/listsig.c`
- Printed:

		BUG: buffer "hello", signal of the list delivered the value 0, expected 42

## aio_cancel() returns AIO_ALLDONE for AIOs in progress, and for a closed descriptor

- Line 600, high, ran on Windows.
- Problem: aio_cancel() only looks at the queue. If an AIO has been started already, it returns AIO_ALLDONE (or AIO_CANCELED, if it cancelled another one), not AIO_NOTCANCELED. Programs then free or reuse the buffer and the struct aiocb while Windows still reads into them. With a closed descriptor, it returns AIO_ALLDONE, too, instead of failing with EBADF.
- Example: aio_read() of 64 MB, then aio_cancel (fd, &cb) = 0 (AIO_ALLDONE) while aio_error() = EINPROGRESS, expected AIO_NOTCANCELED. close (fd); aio_cancel (fd, NULL) = 0, expected -1 with EBADF.
- Fix: Check the descriptor first. After the loop, return AIO_NOTCANCELED if a slot in evt_aiocbs belongs to a matching AIO that isn't done; a worker must mark what it has taken from the queue, too.
- Run: `./run aio/cancel2.c`
- Printed:

		BUG: aio_cancel() = 0, then aio_error() = 119 (Operation now in progress), expected 2 (AIO_NOTCANCELED) / BUG: aio_cancel() with a closed descriptor = 0, errno 0, expected -1, 9 (EBADF)

## aio_cancel() crashes if the process hasn't used another aio function before

- Line 558, medium, ran on Windows.
- Problem: aio_cancel() is the only function that enters workcrit without calling aioinit() first. So the critical section is still all zeros, which Windows takes for a locked one without debug information, and the process gets a segmentation fault. In a child process this also happens if the parent has used AIO, because the variables are NO_COPY.
- Example: fd = open (...); aio_cancel (fd, NULL), e.g. in general cleanup code: SIGSEGV, expected AIO_ALLDONE.
- Fix: If aioinitialized isn't negative, call aioinit(), or return AIO_ALLDONE after checking the descriptor.
- Run: `./run aio/cancel.c`
- Printed:

		BUG: aio_cancel() as the first aio function: Segmentation fault, expected AIO_ALLDONE

## aio_read() at the end of a file fails with ENODATA instead of returning 0

- Line 238, medium, ran on Windows.
- Problem: Windows finishes a read at or after the end of a file with STATUS_END_OF_FILE. aiowaiter() treats that as an error, so aio_error() returns ENODATA and aio_return() -1. A program that reads a file until it gets 0 bytes sees an I/O error instead.
- Example: aio_read() with aio_offset = 5 of a file with 5 bytes: aio_error() = 61 (ENODATA), aio_return() = -1, expected 0 and 0.
- Fix: Treat STATUS_END_OF_FILE in aiowaiter() as success with 0 bytes, as fhandler_disk_file::pread() does. Tried in a changed DLL: eof.c printed ok.
- Run: `./run aio/eof.c`
- Printed:

		BUG: offset 5 of 5: aio_read() = 0, aio_error() = 61 (No data available), aio_return() = -1, expected 0 and 0

## An AIO that fails to start stays in progress forever, and 8 of them block all AIO

- Line 710, medium, ran on Windows.
- Problem: If pread() or pwrite() fails at once (EBADF for the wrong access mode, EFAULT, EINVAL for a negative offset, EBUSY for a locked range), nobody releases the slot that asyncread()/asyncwrite() took. And aio_errno stays at EINPROGRESS or EBUSY, so aio_error() says EINPROGRESS forever, and trying again gives EAGAIN. After 8 such failures no slot is left, and no AIO of the process ever finishes again.
- Example: 8 times aio_read() on a write-only descriptor, then a correct aio_read() of another one: it returns 0, but aio_error() stays EINPROGRESS, expected 0.
- Fix: In asyncread() and asyncwrite(), release the slot if pread()/pwrite() fails without having set the event, and in the default: branches of aio_read() and aio_write() (900) store the error in aio_errno.
- Run: `./run aio/slotleak.c`
- Printed:

		BUG: good aio_read() after 8 bad ones = 0, aio_error() after up to 3 s = 119 (Operation now in progress), expected 0

## lio_listio(LIO_NOWAIT) never notifies if one of its AIOs fails or is cancelled

- Line 958, medium, ran on Windows.
- Problem: lio_count only goes down when an AIO ends normally. If aio_read() or aio_write() fails in lio_listio(), or aio_cancel() (567) cancels one of the AIOs, the count never reaches 0. So the signal or thread of the list never comes, and a program that waits for it hangs. A list with only LIO_NOPs fails with EAGAIN instead of notifying; if a LIO_NOP comes last and the others are already done, the notification is lost, too.
- Example: lio_listio (LIO_NOWAIT, {read from a closed descriptor, good read}, 2, &sig): no signal, expected one. The same if aio_cancel() cancels one of 24 reads from pipes, and the other 23 finish (cancellist.c).
- Fix: Move the code that decrements lio_count and notifies at 0 into a function, and also call it for failed, skipped and cancelled AIOs. Start with a count of nent + 1, and drop the extra one at the end of lio_listio().
- Run: `./run aio/listfail.c`
- Printed:

		BUG: closed descriptor, read: lio_listio() = 0, errno 0, aio_error() 119 and 0, 0 signals after up to 2 s, expected 1 (cancellist.c: BUG: aio_cancel() = 1, aio_error() = 140 (Operation canceled), 0 AIOs in progress, 0 signals of the list, expected 1)

## aio_fsync() ignores earlier aio_write()s, never notifies, and can leave an old error

- Line 641, medium, ran on Windows.
- Problem: aio_fsync() just calls fsync() at once. aio_write()s that are still queued aren't flushed, although their data should be on the disk when aio_fsync() is done. It never sends the notification of aio_sigevent, so a program that waits for it hangs. On success it doesn't set aio_errno, so with a struct aiocb that was used before, aio_error() returns EINVAL, which aio_return() had left there.
- Example: 32 aio_write(), then aio_fsync (O_SYNC, &sy): when aio_error (&sy) is 0, 13 writes are still in progress, expected none. aio_write (&cb), aio_return (&cb), aio_fsync (O_SYNC, &cb): aio_error() = EINVAL and no signal, expected 0 and one signal.
- Fix: Queue it as an operation of its own, which a worker runs once all earlier AIOs of the descriptor are done, and finish it like the others: set aio_rbytes and aio_errno, then notify.
- Run: `./run aio/fsync.c`
- Printed:

		BUG: aio_fsync() with the same struct aiocb = 0, aio_error() = 22 (Invalid argument), aio_return() = -1, expected 0, 0, 0 / BUG: aio_fsync(): 0 signals after up to 2 s, expected 1 / BUG: 32 aio_write(), aio_fsync(): when the latter is done, 13 writes are in progress, expected 0

## Several aio_write()s to one pipe or socket can arrive in the wrong order

- Line 426, medium, ran on Windows.
- Problem: Up to 8 workers take AIOs from the queue and call write() at the same time, also for the same descriptor. POSIX guarantees that AIOs write in the order of the calls if the file can't seek, and glibc does all AIOs of one descriptor one after another. So the data of a pipe or socket gets mixed up silently; several aio_read()s of one stream have the same problem.
- Example: 32 aio_write()s of one byte each to a pipe: "ACBDEFG...", expected "ABCDEFG...".
- Fix: Let a worker skip queued AIOs whose descriptor another worker is using for a synchronous read() or write(), so that there is one at a time per descriptor, in the order of the queue.
- Run: `./run aio/order.c`
- Printed:

		BUG: 72 of 100 rounds had the wrong order, e.g. ACBDEFGHIJKLMNOPQRSTUVWXYZabcdef

## Parallel aio_read()s of a text-mode file return the data of other offsets

- Line 493, medium, ran on Windows. The list has it at winsup/cygwin/fhandler/disk_file.cc:1973, because [that file](../fhandler-disk_file/bugs.md) has the same bug.
- Problem: For files that can't use a second handle (text mode, mandatory locks) and for devices that can seek, an AIO is done as lseek(), read(), lseek() on the program's own file position. Several workers and the calling thread do that at the same time without a lock. So reads get the data of another offset, writes can go to a wrong one, and the program's file position can end up changed, even if the program has only one thread.
- Example: 32 aio_read()s at different offsets of a file opened with O_TEXT: about 6% return the data of another offset, and lseek (fd, 0, SEEK_CUR) is different afterwards; expected the right data and an unchanged position.
- Fix: Use a lock around lseek(), read() or write(), lseek(), both here and in the non_atomic branches of pread() and pwrite() in fhandler/disk_file.cc.
- Also in: fhandler/disk_file.cc
- Run: `./run aio/text.c`
- Printed:

		BUG: of 3200 reads, 199 got the data of another offset, 1 a wrong length; the file position changed in 77 of 100 rounds; expected 0

## pread() during aio_read()s of the same descriptor makes either fail with EBADF

- Line 284, medium, ran on Windows. The list has it at winsup/cygwin/fhandler/disk_file.cc:1847, because [that file](../fhandler-disk_file/bugs.md) has the same bug.
- Problem: AIO needs an asynchronous second handle, pread() and pwrite() a synchronous one, and both are kept in the same prw_handle. So each call closes the handle of the other kind and opens a new one (fhandler/disk_file.cc:1846 and 1950), without a lock. As the workers call pread() at any time, a thread can use a handle that another one has just closed. Such a failed AIO also keeps its slot, so others hang.
- Example: 32 aio_read()s, then pread() in the same thread: pread() = -1 with EBADF, or aio_error() = EBADF; expected success. mixthread.c shows the same with one thread for pread() and one for aio_read().
- Fix: In fhandler/disk_file.cc, keep two handles, one for AIO and one for pread() and pwrite(), and open each only once, under a lock.
- Also in: fhandler/disk_file.cc
- Run: `./run aio/mixpread.c`
- Printed:

		BUG: 18 of 140 pread() were wrong, e.g. -1, errno 9 (Bad file descriptor); 9 of 224 aio_read(), e.g. error 9; expected 0

## aio_read() on a pipe or socket overwrites aio_nbytes, so the next read is too short

- Line 506, medium, ran on Windows.
- Problem: fhandler's read() takes the length by reference and stores the result there, and the worker passes aio->aio_nbytes itself. So after the AIO, aio_nbytes in the program's struct aiocb is the number of bytes read, 0 at the end of the file, or (size_t) -1 after an error. A program that uses the struct again reads too little, or passes a huge length.
- Example: aio_read() with aio_nbytes = 99 on a pipe that contains "hi", then again with the same struct aiocb when it contains "hello world": 2 bytes, expected 11.
- Fix: Pass a local copy of aio_nbytes to cfd->read(), and take the result from it.
- Run: `./run aio/nbytes.c`
- Printed:

		BUG: read 2 bytes "he", aio_nbytes = 2, expected 11, "hello world", 99

## lio_listio(LIO_WAIT) returns 0 although one of the AIOs failed

- Line 999, medium, ran on Windows.
- Problem: With LIO_WAIT, lio_listio() must return -1 with errno EIO if any of the AIOs failed. It ignores the results of aio_read() and aio_write() as well as the final state of the AIOs, and always returns 0. A program that only checks this return value doesn't notice lost writes.
- Example: lio_listio (LIO_WAIT) with a LIO_READ on a write-only descriptor: 0, expected -1 with errno EIO.
- Fix: After waiting, return -1 with EIO if aio_error() of any AIO in the list isn't 0. This needs the fixes for aiosuspend() and for AIOs that fail to start.
- Run: `./run aio/waiterr.c`
- Printed:

		BUG: lio_listio (LIO_WAIT) with a read that fails = 0, errno 9 (Bad file descriptor), aio_error() = 119, expected -1, 5, 9

## Each SIGEV_THREAD notification leaks a pthread_attr

- Line 126, low, ran on Windows.
- Problem: Without sigev_notify_attributes, aionotify_on_pthread() calls pthread_attr_init(), which allocates an object in Cygwin, and never pthread_attr_destroy(). So each notification loses 80 bytes.
- Example: 1000 aio_write()s with SIGEV_THREAD and without attributes: 80000 more bytes in use, expected 0.
- Fix: Call pthread_attr_destroy (&default_attr) after pthread_create() if default_attr was used.
- Also in: posix_timer.cc
- Run: `./run aio/attrleak.c`
- Printed:

		BUG: 1000 AIOs with SIGEV_THREAD: 80000 bytes more in use

## Threads that use AIO for the first time at the same moment can hang

- Line 339, low, ran on Windows with a changed DLL.
- Problem: aioinit() tests aioinitialized >= 0 and then adds 1 to it. If another thread finishes the initialization (-1) between the two, the value becomes 0 again. Then this thread waits for a negative value, and the next caller initializes everything a second time, including locks and the queue that are in use.
- Example: 24 threads call aio_read() for the first time at once. With a Sleep() of 0 to 7 ms between the test and the addition, the process hangs within a few tries; if one AIO ran before the threads start, it never does.
- Fix: Use InterlockedCompareExchange (&aioinitialized, 1, 0) instead of adding 1, and let the others wait until the value is negative.
- Printed:

		process 3 hangs / BUG: 1 of 3 processes hung or crashed when 24 threads called aio_read() at once, expected 0 (with the argument "warm": ok: 0 of 24 processes hung or crashed)

## What else was checked

I read all of aio.cc and aio.h, and pread()/pwrite() in fhandler/disk_file.cc, and ran a program for each suspicion on Windows; on Linux, all of them printed ok where the function exists there, except that init.c only makes sense for Cygwin's race. Every suspicion that I could test turned out to be real, all come from the original code of 2018, and the original DLL is back in place. The race in aioinit() needed a changed DLL: the unchanged one hung once in 48 processes with an early version of the program, perhaps for another reason, and not in 121 later ones. I left out that 8 blocked reads of pipes or sockets stop all other AIOs, because AIO_MAX is 8 and glibc has a similar limit, and that a queued AIO uses whatever file the descriptor number belongs to after close(), because I believe that glibc does the same (I didn't test it).
