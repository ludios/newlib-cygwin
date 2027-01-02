# Bugs found in winsup/cygserver/process.cc

[README.md](../README.md) explains this.

## Any user can read and write the memory of every process through cygserver

- Line 51, high, ran on Windows.
- Problem: process::process() opens whatever Windows pid the client writes into its request, and nobody checks that the client is that process. Normally cygserver runs as a service under LocalSystem, and it enables SeDebugPrivilege, so it can open almost every process. msgsnd() then copies from the named process at an address that the client chooses, and msgrcv() writes to it, so an ordinary user can take over the processes of others.
- Example: A program that isn't elevated sends msgsnd() and msgrcv() requests with the pid of an elevated process, and an address in it. Actual: msgsnd() sends the other process's password, and msgrcv() overwrites it, although OpenProcess() of that process fails with error 5. Expected: an error. I also ran it with an attacker that really wasn't elevated, and with an elevated victim and cygserver, with the same result.
- Fix: Before the serve() functions in msg.cc, sem.cc and shm.cc call process_cache::process(), get the real pid with GetNamedPipeClientProcessId() on the connection's pipe, and refuse the request with EACCES if ipcblk.winpid is another one. That is always the sender's own pid, also in the request after fork().
- Also in: cygserver/msg.cc, cygserver/sem.cc, cygserver/shm.cc
- Run: `ADMIN=1 T=60 ./run cygserver-process/spy.c`
- Printed:

		BUG: msgsnd() with the pid of another process returned 0 and sent: "password 1234", expected: an error

## cygserver copies IPC data to or from a wrong process after a client was killed

- Line 31, medium, ran on Windows.
- Problem: The serve() functions in msg.cc, sem.cc and shm.cc release the process object at once, but use it until the end of the request (td->client->handle()). If the client ends meanwhile, process_cleanup deletes the object and closes its handle. A process that connects at that moment can get the same memory, and then the rest of the message is written into that process, or read from it.
- Example: Several processes call msgsnd() and msgrcv() with 1000 bytes, and some of them are ended with TerminateProcess() (as by kill -f or the task manager) while new ones start. Actual: after 3 to about 900 killed processes, a buffer of an uninvolved process was overwritten, or a message contained bytes of another process than its sender. Expected: no other process notices. A plain SIGKILL doesn't show it in a single-threaded program, because it waits until the call returns.
- Fix: Count the users of each process object: process_cache::process() increases the count, and the end of serve() decreases it. Delete the object only after the cleanup, when the count is 0.
- Also in: cygserver/msg.cc, cygserver/sem.cc, cygserver/shm.cc
- Run: `T=90 ./run cygserver-process/wrong.c`
- Printed:

		BUG: cygserver wrote bytes 408 to 439 of the message for process no. 0 into process no. 4

## With more than 62 processes, cygserver doesn't notice that most of them have ended

- Line 325, medium, ran on Windows.
- Problem: wait_for_processes() starts one thread for each 62 processes, and gives each of them a pointer to the same local variable p. The next round of the loop overwrites p before the thread has read it, so the first threads wait for the handles of a later block, and nobody waits for those of the first ones. Ended processes then stay in the cache until something else wakes cygserver up, and if the cache is full, new processes are refused and don't wake it up either.
- Example: cygserver -p 80, 80 processes that have called msgget(), then the 20 with the lowest Windows pids are killed. Actual: 5 s later, msgget() in a new process still fails with EAGAIN. Expected: success, as with -p 30. The README recommends values such as 124 for -p.
- Fix: Declare an array pcache_wait_t p[5] before the loop, next to main_wait_array, and give each thread the address of its own element.
- Run: `T=90 ./run cygserver-process/cache.c`
- Printed:

		BUG: cygserver -p 80: 5 s after 20 of 80 processes have ended, msgget() in a new one: failed, errno 11 (Resource temporarily unavailable), expected: success

## cygserver exits if a process is killed while it calls shmget()

- Line 482, medium, ran on Windows.
- Problem: The cause is in bsd_helper.cc, line 464: vm_object_duplicate() calls panic(), which ends cygserver, if it can't duplicate the handle of the shared memory into the client. That fails with error 5 if the client has ended since it sent the request. thread::dup_signal_arrived() in process.cc meets the same failure just before, but only logs it. All shared memory, semaphores and message queues of all users are gone then.
- Example: Processes call shmget() in a loop, and get ended with TerminateProcess() (as by kill -f or the task manager). Actual: cygserver exits with status 1, without options after about 700 processes (2 of 3 such runs), with -d, which makes it slower, after 7 to 28. Expected: it goes on. A plain SIGKILL doesn't show it in a single-threaded program, because it waits until the call returns.
- Fix: In bsd_helper.cc, let vm_object_duplicate() log the error and return NULL instead of calling panic(), and let shmget() in sysv_shm.cc return an error then.
- Run: `T=100 ./run cygserver-process/killed.c 400 -d`
- Printed:

		BUG: cygserver ended with exit status 1 when process no. 22 was killed in shmget(), expected: it goes on

## cygserver loops forever if a client ends with the Windows exit code 259

- Line 432, low, ran on Windows.
- Problem: check_and_remove_process() takes the exit code 259 (STILL_ACTIVE) for a process that still runs. But the handle of the ended process is signalled, so wait_for_processes() returns at once, again and again. cygserver then uses a whole CPU until it is restarted, and the process keeps its place in the cache forever.
- Example: A program calls msgget(), then cygwin_internal (CW_EXIT_PROCESS, 259, 1) or TerminateProcess() with 259. Actual: cygserver uses 5.0 s of CPU time in 5 s, and with -p 1 it refuses the next client. Expected: 0.0 s and no refusal, as with the exit code 258. exit() of Cygwin never produces this code.
- Fix: Decide with WaitForSingleObject (`_hProcess`, 0) == WAIT_OBJECT_0 whether the process has ended, and keep that in a flag of its own, which is_active() returns, instead of comparing the exit code with STILL_ACTIVE.
- Run: `T=60 ./run cygserver-process/exit259.c`
- Printed:

		BUG: a client exited with 259, then cygserver used 5.0 s of CPU time in 5 s, expected 0.0

## What else was checked

I read process.cc and process.h completely, with the queue, the serve() functions, bsd_helper.cc, bsd_mutex.cc and the client side in the DLL; the file is the same upstream. These suspicions were wrong: the sizes of the wait arrays (310 processes fit exactly), lost wakeups of `_cache_add_trigger`, reused pids (the open handle prevents that), and closing INVALID_HANDLE_VALUE (harmless). With a full cache, msgrcv() also returns garbage instead of -1, but the cause is rcvval() in cygserver_msg.h, and the agent for sysv_msg.cc already has a program for that (gone.c), so I left it out. I didn't check whether a multithreaded program that exits while another thread is in an IPC call also triggers the second and fourth bug, but I expect it to.
