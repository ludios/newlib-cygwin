# Bugs found in winsup/cygwin/aio.cc

[README.md](../README.md) explains this.

## aio_suspend() and lio_listio(LIO_WAIT) don't wait for the AIOs

- Line 781, high, ran on Windows.
- Problem: aiosuspend() only looks at AIOs whose aio_liocb is set, which only lio_listio() with LIO_NOWAIT and a sigevent does. For all others it returns at once, as if everything were done. For AIOs of such a list, it waits with sigtimedwait() for their own signals instead of for their end, so with SIGEV_NONE or SIGEV_THREAD it waits forever, or until the timeout, and with SIGEV_SIGNAL it takes the signal away from the handler.
- Example: aio_read (&cb); aio_suspend (list, 1, NULL); aio_error (&cb) gives EINPROGRESS, expected 0. The same after lio_listio (LIO_WAIT, ...). After lio_listio (LIO_NOWAIT, l, 1, &sig) with SIGEV_NONE in the struct aiocb, aio_suspend() never returns (suspendlio.c).
- Fix: Drop the aio_liocb condition, and wait for an event or condition variable that is signalled whenever an AIO is finished or cancelled, interruptible by signals, instead of sigtimedwait(). lio_listio() must then also handle the return value -1, which it would use as an index (996).
- Run: `./run aio/suspend.c`
- Printed:

		BUG: aio_suspend() without a timeout = 0, then aio_error() = 119 (Operation now in progress), expected 0 / BUG: lio_listio (LIO_WAIT) = 0, then aio_error() = 119 (Operation now in progress), expected 0 / suspendlio.c: BUG: aio_suspend() still waits after 10 s: Alarm clock

## SIGEV_THREAD never calls the function if sigev_signo is 0

- Line 685, high, ran on Windows.
- Problem: aio_read() and aio_write() (875) turn every sigevent whose sigev_signo is 0 into SIGEV_NONE. But sigev_signo has no meaning for SIGEV_THREAD, and programs normally leave it at 0. So the notification never comes, and a program that waits for it hangs.
- Example: aio_write() with sigev_notify = SIGEV_THREAD, sigev_notify_function = f and the rest zeroed: f is never called, expected one call.
- Fix: Only do this if sigev_notify is SIGEV_SIGNAL (which is 0, so a zeroed sigevent still doesn't signal). Tried in a changed DLL: thread0.c printed ok.
- Run: `./run aio/thread0.c`
- Printed:

		BUG: SIGEV_THREAD with sigev_signo = 0: aio_error() = 0, aio_return() = 100, function called with 0, expected 7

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
