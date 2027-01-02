# Bugs found in winsup/cygserver/process.cc

[README.md](../README.md) explains this.

## With more than 62 processes, cygserver doesn't notice that most of them have ended

- Line 325, medium, ran on Windows.
- Problem: wait_for_processes() starts one thread for each 62 processes, and gives each of them a pointer to the same local variable p. The next round of the loop overwrites p before the thread has read it, so the first threads wait for the handles of a later block, and nobody waits for those of the first ones. Ended processes then stay in the cache until something else wakes cygserver up, and if the cache is full, new processes are refused and don't wake it up either.
- Example: cygserver -p 80, 80 processes that have called msgget(), then the 20 with the lowest Windows pids are killed. Actual: 5 s later, msgget() in a new process still fails with EAGAIN. Expected: success, as with -p 30. The README recommends values such as 124 for -p.
- Fix: Declare an array pcache_wait_t p[5] before the loop, next to main_wait_array, and give each thread the address of its own element.
- Run: `T=90 ./run cygserver-process/cache.c`
- Printed:

		BUG: cygserver -p 80: 5 s after 20 of 80 processes have ended, msgget() in a new one: failed, errno 11 (Resource temporarily unavailable), expected: success

## What else was checked

I read process.cc and process.h completely, with the queue, the serve() functions, bsd_helper.cc, bsd_mutex.cc and the client side in the DLL; the file is the same upstream. These suspicions were wrong: the sizes of the wait arrays (310 processes fit exactly), lost wakeups of `_cache_add_trigger`, reused pids (the open handle prevents that), and closing INVALID_HANDLE_VALUE (harmless). With a full cache, msgrcv() also returns garbage instead of -1, but the cause is rcvval() in cygserver_msg.h, and the agent for sysv_msg.cc already has a program for that (gone.c), so I left it out. I didn't check whether a multithreaded program that exits while another thread is in an IPC call also triggers the second and fourth bug, but I expect it to.
