# Bugs found in winsup/cygwin/shm.cc

[README.md](../README.md) explains this.

## shmget(), fork(), then shmat() in the child crashes cygserver

- Line 240, high, ran on Windows.
- Problem: cygserver only knows a process after shmget(), or after fork() with something attached (fixup_shms_after_fork() returns early otherwise). A child that only inherited the id sends the shmat request without being known, so ipc_p_vmspace() in cygserver/bsd_helper.cc finds nothing, and leaves p_vmspace as it came from the client's uninitialized stack; kern_shmat() then follows this pointer. So cygserver dies with SIGSEGV, for all processes of all users, and a malicious client can make it write through a pointer of its choice.
- Example: id = shmget (IPC_PRIVATE, 65536, IPC_CREAT | 0600); if (fork () == 0) shmat (id, NULL, 0); -- shmat() fails with EINVAL, and cygserver has crashed; expected: success. The same happens with shmdt() in a process that hasn't used shared memory (only sometimes, it depends on the stack), and with fork() of a process that has something attached after cygserver was restarted (restart.c).
- Fix: In cygserver/shm.cc, call ipcexit_creat_hookthread() before ipc_p_vmspace() for SHMOP_shmat, too. Let ipc_p_vmspace() always set p_vmspace (to NULL if nothing is found), and let shmdt() and shmfork_myhook() in sysv_shm.cc cope with NULL (EINVAL for shmdt).
- Run: `./run shm/forkshmat.c`
- Printed:

		BUG: child's shmat() failed (errno 22); cygserver died (wait status 0xb); parent's shmctl(IPC_STAT) = -1, errno 88, nattch -1; expected: success, still runs, 0, 0, 0

## shmget() gives a full-access handle to processes without permission for the segment

- Line 362, high, ran on Windows.
- Problem: shmget (key, 0, 0) succeeds without any permission, as on Linux. But cygserver's reply already contains a duplicate of the section handle with all access rights (vm_object_duplicate() in shmget_existing(), cygserver/sysv_shm.cc), because shmat() maps it before it asks cygserver for permission. So any local user who can talk to cygserver can read and change segments with mode 0600 of other users, by mapping the handle with MapViewOfFile().
- Example: On a segment with mode 0, a process that isn't elevated gets EACCES from shmat (id, NULL, SHM_RDONLY), but then finds the handle among its own handles, maps it with FILE_MAP_ALL_ACCESS, and reads the content. Shown with one user and mode 0; the code makes no difference between users.
- Fix: Let cygserver duplicate the handle in its shmat(), after ipcperm(), and only with the rights that were asked for (SECTION_MAP_READ for SHM_RDONLY), and let shmat() in the DLL map the view after that.
- Run: `CC_ARGS=-lntdll ./run shm/secret.c`
- Printed:

		BUG: a process without permission has 1 handles to the segment; what it reads with one: 'secret'; expected: none

## shmat() ignores the address that it is given

- Line 225, medium, ran on Windows.
- Problem: shmat() computes and checks attach_va, but never uses it: the view is always mapped where mmap_alloc.alloc (NULL, ...) says. The address got lost in 2009, when NtMapViewOfSection() replaced MapViewOfFileEx() (commit 1e4e6ee8f4ee). So programs that need a segment at the same address in several processes, e.g. because it contains pointers, silently get another address.
- Example: shmat (id, 0x6ffffff00000, 0), where nothing is mapped, returns 0x6fffffff0000; expected 0x6ffffff00000. With an address that is in use, it succeeds elsewhere; expected -1 with EINVAL.
- Fix: Use attach_va as the base address if it isn't NULL, and only call mmap_alloc.alloc() otherwise. If the mapping fails at the given address, return EINVAL.
- Run: `./run shm/shmaddr.c`
- Printed:

		BUG: shmat (id, 0x6ffffff00000, 0) = 0x6fffffff0000, errno 0; expected 0x6ffffff00000

## shmat() of an unreadable segment loops forever if another segment is attached

- Line 388, medium, ran on Windows.
- Problem: shmget() asks cygserver for the size with IPC_STAT. If the process may not read the segment, that fails, and the entry gets the size argument, which is 0 when shmat() calls shmget() itself. mmap_alloc.alloc() with size 0 then looks at the same address again and again if the last address that it returned is in use, and never returns; this happens before cygserver could refuse with EACCES.
- Example: A process has one segment attached, and calls shmat (id2, NULL, 0) with the id of a segment that it may not read, e.g. one with mode 0600 of another user. It uses 100 % of a CPU forever, and even SIGKILL doesn't end it, only kill -f; expected: -1 with EACCES.
- Fix: Get the size from the handle with NtQuerySection() instead of IPC_STAT, or let cygserver send it with the reply to shmget.
- Run: `T=60 ./run shm/denied.c`
- Printed:

		BUG: shmat() of an unreadable segment still hasn't returned after 10 s; expected -1 with errno 13 (EACCES) at once

## shmat() fails with EINVAL if several threads call it at the same time

- Line 225, medium, ran on Windows.
- Problem: mmap_alloc.alloc() only looks for a free address, and remembers it in a variable without a lock. shmat() calls it without a lock, too, and maps the view later. So threads get the same address, and all but one fail with STATUS_CONFLICTING_ADDRESSES, which becomes EINVAL; shmat() doesn't try again.
- Example: 3 threads that start shmat() of different segments at the same moment: 4098 of 9000 calls failed with EINVAL; expected 0. Without synchronizing the threads, about 1 of 2000 calls failed.
- Fix: Hold the lock of the lists (SLIST_LOCK) around mmap_alloc.alloc() and NtMapViewOfSection(), and try again with a new address after STATUS_CONFLICTING_ADDRESSES, because mmap() in another thread can take the address, too.
- Run: `T=90 ./run shm/threads.c`
- Printed:

		BUG: 4098 of 9000 calls of shmat() failed (last errno: 22); expected 0

## fork() succeeds, but the child's shared memory is missing if cygserver refuses or is stopped

- Line 133, medium, ran on Windows.
- Problem: If the request to cygserver fails, fixup_shms_after_fork() returns 0, which means success, without mapping the attached segments. So fork() works, and the child dies with SIGSEGV as soon as it uses the shared memory. This happens when cygserver was stopped, and with more than 62 processes that use XSI IPC, the default of kern.srv.process_cache_size.
- Example: Attach a segment, then fork() 70 children that stay alive and read it: the 62nd and all later ones crash; expected: they work, or fork() fails. Or stop cygserver, then fork() (stopped.c).
- Fix: Don't return after a failed request, but map the segments anyway: that only needs the inherited handles. Otherwise return -1, so that fork() fails, as the caller in fork.cc expects.
- Run: `T=90 ./run shm/limit.c`
- Printed:

		BUG: of 63 children, 61 could use the shared memory, 2 crashed; expected 0 crashes (fork() failed 0 times)

## shmdt() returns 0 for an address that isn't attached

- Line 308, medium, ran on Windows.
- Problem: If cygserver's shmdt() fails, it only sets the error code of the reply; the return value stays 0 (unlike in the other calls). shmdt() in the DLL only looks at retval(), which ignores the error code, so it reports success. For the same reason, if cygserver dies during a request, shmdt() returns 2: what retval() reads then is still the operation code of the request.
- Example: shmdt() twice with the same address, or with any wrong address: returns 0; expected -1 with EINVAL.
- Fix: In cygserver_shm.h, let retval() return -1 if error_code() is set, and ptrval() NULL. The same check helps in cygserver_msg.h and cygserver_sem.h, where only the case of the missing reply is wrong.
- Also in: local_includes/cygserver_msg.h, local_includes/cygserver_sem.h
- Run: `./run shm/shmdt.c`
- Printed:

		BUG: shmdt (wrong address) = 0, errno 0; expected -1, 22

## cygserver exits if a process ends while it is in shmget()

- Line 354, medium, ran on Windows. The list has it at winsup/cygserver/process.cc:482, because [that file](../cygserver-process/bugs.md) has the same bug.
- Problem: cygserver answers shmget() by duplicating the handle into the calling process. If that process is just ending, DuplicateHandle() fails with error 5, and vm_object_duplicate() in cygserver/bsd_helper.cc calls panic(), which ends cygserver for all processes of all users, and all segments, semaphores and message queues with it.
- Example: A program calls `_exit()` while other threads of it are in shmget(), or it gets terminated at that moment. After 2 to 8 such processes, cygserver had exited with "!DuplicateHandle in vm_object_duplicate failed, 5"; expected: it goes on.
- Fix: In vm_object_duplicate(), log the failure and return NULL instead of calling panic(), and let shmget() fail then.
- Run: `T=110 ./run shm/exitrace.c`
- Printed:

		BUG: after 5 processes that ended during shmget(), cygserver ended (wait status 0x100); expected: still runs

## With kern.ipc.shm_allow_removed, shmat() of a removed segment hangs

- Line 178, medium, ran on Windows.
- Problem: If shmat() doesn't know the id yet, it calls shmget() with IPC_KEY_IS_SHMID. shmget_existing() in cygserver/sysv_shm.cc takes a segment with SHMSEG_REMOVED for one that is just being created, and waits for the end of that, which never comes. So the option, which shall allow what Linux does, only works for processes that already know the id.
- Example: With "kern.ipc.shm_allow_removed yes" in cygserver.conf: process A attaches a segment and calls shmctl (id, IPC_RMID, 0), then process B, which wasn't forked from A after shmget() (or has called exec), calls shmat (id, NULL, 0). It waits until a signal arrives; expected: success, as on Linux.
- Fix: In shmget_existing(), don't wait if IPC_KEY_IS_SHMID is set: nobody can know the id of a segment that isn't finished yet.
- Run: `T=60 ./run shm/removed.c`
- Printed:

		BUG: shmat() of a removed segment that is still attached elsewhere hasn't returned after 5 s; expected: at once

## A process keeps the memory of a segment that another process removed

- Line 392, low, ran on Windows.
- Problem: shmget() puts an entry with a handle of the section into ssh_list. Only shmctl (IPC_RMID) of the same process or its last shmdt() remove it. If the process never attaches the segment, and another one removes it, the handle stays open until the process ends, and keeps the whole segment in memory, although cygserver no longer counts it.
- Example: Call shmget (IPC_PRIVATE, 19 MB) 10 times, and let a child (or ipcrm) remove each segment: the process still has 10 handles, which keep 180 MB allocated; expected 0.
- Fix: Only get the handle from cygserver in shmat(), and close it after the last shmdt(), so that shmget() keeps nothing.
- Run: `CC_ARGS=-lntdll ./run shm/rmidleak.c`
- Printed:

		BUG: 10 of 10 segments are removed, but this process still has 10 handles to their sections, 180 MB; expected 0

## exec() passes the handles of all segments on to the new program

- Line 382, low, ran on Windows.
- Problem: cygserver creates the handles as inheritable, because the child of fork() needs them. Nothing closes them or makes them non-inheritable before exec(), so each program that the process starts gets them, doesn't know them, and passes them on, too. A removed segment stays in memory as long as any of these programs runs, e.g. a daemon.
- Example: Attach 3 segments, fork(), and execl() in the child: the new program has 3 section handles that it doesn't know; expected 0, because on Linux exec() detaches everything.
- Fix: Before exec() creates the process, clear HANDLE_FLAG_INHERIT of all handles in ssh_list, and set it again if exec() fails.
- Run: `CC_ARGS=-lntdll ./run shm/execleak.c`
- Printed:

		BUG: after execl(), the new program has 3 handles to shared memory sections that it doesn't know; expected 0

## What else was checked

I read shm.cc and what it depends on (cygserver's shm.cc, sysv_shm.cc, bsd_helper.cc and process.cc, client.cc, the pipe transport, mmap_alloc.cc), and ran programs against a real cygserver; the shmat(), shmdt(), fork and removed-segment programs also ran on Linux, where they print ok. About 20 errno cases of shmget(), shmat() and shmctl() were right, except that shmctl (id, IPC_SET, bad pointer) fails with EINVAL instead of EFAULT, which I left out as trivial. I could not settle one more race, seen only in the code: shmat() may return EINVAL if another thread's last shmdt() deletes the entry between shmat()'s internal shmget() and its second search of the list. I also left out that ref_count is decremented without the lock on error paths, because it practically never matters.
