# Bugs found in winsup/cygwin/sched.cc

[README.md](../README.md) explains this.

## With more than 64 CPUs, all affinity functions mix up the CPUs of different processor groups

- Line 466, medium, ran on Windows.
- Problem: getgroup() and setgroup() take NBBY * sizeof (cpu_set_t) = 1024 bits as the size of a word of the set, but a word (`__cpu_mask`) has 64 bits. So they always use `__bits[0]`, and shift it by 64 or more for the second group, which is undefined, and on x86 is a shift by 0. CPUs 64 to 127 are treated as if they were CPUs 0 to 63.
- Example: On a PC with 2 groups of 64 CPUs: sched_getaffinity(0) reports 64 CPUs instead of 128. pthread_getaffinity_np() of a thread in group 1 reports CPUs 0 to 63 instead of 64 to 127. pthread_setaffinity_np() and sched_setaffinity(), and so taskset, always fail with EINVAL, both for {3} and for {67}, because both groups or none seem to be meant.
- Fix: Use NBBY * sizeof (`__cpu_mask`) for wordsize in getgroup() and setgroup(). After that, `__sched_getaffinity_sys()` also needs the real number of CPUs of each group (GetActiveProcessorCount), as its fullmask claims 128 CPUs for groups of 64 + 32.
- Run: `./run sched/groups.c`
- Printed:

		BUG sched_getaffinity, CPUs of 128: 64, expected 128 / pthread_setaffinity_np ({3}) BUG result: 22, expected 0. (The DLL is unchanged, but the VM has only 16 CPUs, so the program redirects the DLL's imports GetLogicalProcessorInformationEx, GetProcessGroupAffinity, Get/SetThreadGroupAffinity to functions that describe 2 groups of 64 CPUs. With the fix below in a changed DLL, every line is ok.)

## sched_setaffinity() always fails on Windows 11 with more than one processor group

- Line 684, medium, ran on Windows.
- Problem: sched_setaffinity() only calls SetProcessAffinityMask() if GetProcessGroupAffinity() returns exactly one group, and fails with EINVAL otherwise. Since Windows 11 and Server 2022, a process belongs to all groups from the start, so this is never the case on a PC with several groups, until something has restricted the process. Microsoft documents that SetProcessAffinityMask() works there for the primary group, unless threads were explicitly moved out of it.
- Example: On Windows 11 with 2 groups of 40 CPUs, "taskset -c 3 PROGRAM" or sched_setaffinity (0, size, {3}): fails with EINVAL, expected success. With 2 groups of 64, the bug in getgroup() causes the same error earlier, so both must be fixed.
- Fix: If there are several groups, also call SetProcessAffinityMask() if the wanted group is the primary group of the process. For another group, call SetThreadGroupAffinity() for each thread, and only fail if Windows refuses.
- Run: `./run sched/setgroups.c`
- Printed:

		BUG: in both groups, as on Windows 11, sched_setaffinity (0, {3}): -1, Invalid argument, expected 0. (The DLL is unchanged, but the program emulates the answers of Windows for 2 groups of 40 CPUs. That a default process has all groups on Windows 11 is from Microsoft's documentation of GetProcessGroupAffinity and from a comment in .NET's gcenv.windows.cpp, as the VM has only one group.)

## sched_setaffinity(0) pins all threads of the process, not only the calling thread

- Line 686, medium, ran on Windows.
- Problem: On Linux, a pid of 0 means the calling thread. Cygwin changes the affinity of the whole process with SetProcessAffinityMask(), which also replaces that of all other threads. Likewise, sched_getaffinity(0) ignores what pthread_setaffinity_np() has set for the calling thread. Neither the documentation nor a comment mentions this.
- Example: Two worker threads pin themselves, as many programs do: the first with sched_setaffinity (0, size, {1}), then the second with {2}. Then both run on CPU 2, and the main thread may only use CPU 2, too. On Linux, each thread stays on its own CPU, and the main thread keeps all CPUs.
- Fix: If pid is 0 and the process has more than one pthread, use sched_set_thread_affinity() and sched_get_thread_affinity() with GetCurrentThread(). A process with a single thread must still set the process affinity, because programs started by taskset inherit that.
- Run: `./run sched/self.c`
- Printed:

		BUG: worker 0 pinned itself to CPU 1, runs on CPU 2

## sched_getaffinity() succeeds with an incomplete or empty set if the set is too small

- Line 495, medium, ran on Windows.
- Problem: If a processor group doesn't fit into the set, setgroup() leaves it out, but its callers ignore that and report success. Linux fails with EINVAL, which tells programs to try a larger set. In the same way, getgroup() and whichgroup() ignore a group that is only partly in the set, so sched_setaffinity() fails with EINVAL for short sets that Linux accepts.
- Example: sched_getaffinity (0, 1, &set) with 16 CPUs: returns 0 with an empty set, expected -1 and EINVAL. More important: Python's os.sched_getaffinity() begins with a set of 64 bits and doubles it on EINVAL, so with more than 64 CPUs it only returns those of group 0, or none if the process is only in group 1.
- Fix: In `__sched_getaffinity_sys()` and sched_get_thread_affinity(), fail with EINVAL if sizeof_set isn't a multiple of sizeof (`__cpu_mask`) or has fewer bits than the system has CPUs. In the functions that set the affinity, first copy the set into a zeroed cpu_set_t.
- Run: `./run sched/size.c`
- Printed:

		BUG: sched_getaffinity with 1 byte for 16 CPUs: 0, No error, 0 CPUs, expected -1, Invalid argument

## sched_setaffinity() fails with EBADF instead of EPERM for a process of somebody else

- Line 670, low, ran on Windows.
- Problem: The result of OpenProcess() isn't checked. If Windows denies access, GetProcessGroupAffinity() gets a NULL handle and fails with ERROR_INVALID_HANDLE, which becomes EBADF. `__sched_getaffinity_sys()` has the same mistake at line 570.
- Example: A normal user calls sched_setaffinity(), or runs taskset -p, for a process of another user or an elevated one: "Bad file descriptor", expected "Operation not permitted".
- Fix: In both functions, set status to EPERM and go to done if OpenProcess() returns NULL.
- Run: `CC_ARGS=-ladvapi32 ./run sched/eperm.c`
- Printed:

		BUG: sched_setaffinity: -1, Bad file descriptor, expected -1, Operation not permitted. (In the program, a child denies the access with a DACL of its own.)

## sched_rr_get_interval() returns twice the real time slice with Windows' default settings

- Line 197, low, ran on Windows.
- Problem: If Win32PrioritySeparation leaves the length of time slices to Windows, which is the default, clients use short ones and servers long ones. The code has this the wrong way round: index 0 of the table is long, and it is used for clients. So clients get double the number of clock ticks, and servers half of it.
- Example: sched_rr_get_interval (0, &ts) on Windows 11 with the default Win32PrioritySeparation of 2: 40 ms, i.e. 4 clock ticks of 10 ms. Expected 20 ms, i.e. 2 ticks. Two busy threads on one CPU really change every 32 ms, which is 2 ticks of 15.6 ms. (That the code counts 10 ms for a tick is a known FIXME.)
- Fix: Write slindex = wincap.is_server () ? 0 : 1. Also turn round the check at line 163, which should be if (forwin): now it asks for the process of the foreground window only if there is no such window.
- Run: `CC_ARGS=-luser32 ./run sched/rr.c`
- Printed:

		BUG: sched_rr_get_interval: 40 ms = 4 clock ticks, expected 20 ms = 2 ticks; measured: 32.1 ms = 2.1 ticks

## What else was checked

I checked every function in sched.cc, with its helpers in miscfuncs.cc and pinfo.cc and its callers; the fork hasn't changed the file, and it is identical in upstream's main. Setting policies, nice values and SCHED_RESET_ON_FORK works across fork(), exec() and other processes, and my suspicion that thread priorities 4 to 11 fail in a process with REALTIME_PRIORITY_CLASS was wrong. I left out that sched_getparam() and pthread_getschedparam() return rounded priorities (e.g. 10 becomes 9), because comments in miscfuncs.cc and in Cygwin's own tests say so on purpose; and new threads and fork() children don't inherit a thread's affinity, unlike on Linux, but that belongs to thread.cc and fork.cc. I couldn't settle two things: the bugs with more than 64 CPUs on real hardware, as the VM has 16 CPUs and the programs emulate the answers of Windows, and whether the inverted check for the foreground window at line 163 has a visible effect, since a foreground process got no longer time slices in this VM.
