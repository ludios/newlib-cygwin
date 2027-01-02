# Bugs found in winsup/cygwin/fhandler/proc.cc

[README.md](../README.md) explains this.

## /proc/cpuinfo overflows a 32 KB buffer with many CPUs; the process dies soon after

- Line 902, high, ran on Windows.
- Problem: format_proc_cpuinfo() writes the text for all CPUs into one tmp_pathbuf buffer of 32768 bytes and never checks the size. A current CPU needs 1600 to 1900 bytes per logical CPU, so the buffer overflows from about 20 logical CPUs on, e.g. on any desktop with 32 threads. At first that only overwrites other path buffers of the thread, which are mostly unused then; from about 100 logical CPUs on it destroys the heap of these buffers, and the next function that takes a path kills the process.
- Example: On a computer with 128 logical CPUs: open ("/proc/cpuinfo", O_RDONLY), read it, then stat ("/usr/bin/awk"). Actual: the process dies with exit status 127 and no message. Expected: stat() returns 0.
- Fix: Use a malloc'ed buffer that grows before each CPU if fewer than about 4 KB are left, as the `__aarch64__` branch of the same function does (its margin of 1024 bytes would be too small here).
- Run: `./run fhandler-proc/manycpus.c`
- Printed:

		BUG: the text for 192 CPUs has 232696 bytes, and the buffer 32768 / BUG: status of a program that reads /proc/cpuinfo with 192 CPUs: 0x7f00, expected 0. The VM has 16 CPUs, so the program replaces its own copies of RtlCheckRegistryKey() and SetThreadGroupAffinity() to get more. The same code copied to Linux needs 51966 bytes on a real Ryzen 9950X3D with 32 threads (cpuinfo-linux.cc).

## Reading /proc/cpuinfo removes the process's CPU affinity

- Line 922, medium, ran on Windows.
- Problem: format_proc_cpuinfo() moves the thread to each CPU with SetThreadGroupAffinity() and afterwards restores only the thread's mask. On Windows 11, moving a thread to a CPU outside of the process's affinity mask adds that CPU to the process's mask, so all new threads and child processes may run on all CPUs from then on. If a Windows job limits the CPUs, the call fails instead: then the function writes a line to the program's stderr for each forbidden CPU, and reports the wrong APIC ids for them.
- Example: taskset 2 bash -c 'nproc; read x < /proc/cpuinfo; nproc' prints 1 and then 16; expected 1 and 1. In a job with JOB_OBJECT_LIMIT_AFFINITY for 2 of 16 CPUs, opening the file writes 14 error messages to stderr (fhandler-proc/job.c).
- Fix: Ask GetProcessAffinityMask() first, and only move the thread to CPUs in that mask. For the others, stay on the current CPU, print no error, and don't restore an orig_group_affinity that was never set.
- Run: `./run fhandler-proc/affinity.c`
- Printed:

		BUG: after reading /proc/cpuinfo, sched_getaffinity() says 0xffff, expected 0x2 / BUG: after reading /proc/cpuinfo, new threads run on the CPUs 0xffff, expected 0x2. job.c prints: BUG: reading /proc/cpuinfo wrote 14 lines to stderr, expected 0

## A DIR of /proc after fork(): readdir() fails, closedir() closes other handles of the child

- Line 248, medium, ran on Windows.
- Problem: opendir() stores a winpids object in the DIR, which holds open process and section handles and mapped memory of every process. A forked child has neither, so its readdir() fails with EFAULT at the first process, and its closedir() closes the same handle numbers, which by then belong to the child's own files and pipes. Also, as long as any process keeps such a DIR open, a process without a parent that has ended, such as a daemon, still seems to exist.
- Example: d = opendir ("/proc"); fork (); in the child: create pipes, then closedir (d). Actual: some of the pipes fail with EBADF or EPIPE; expected: they all work. With the DIR still open, kill a daemon: kill (pid, 0) and stat ("/proc/PID") keep returning 0; expected -1.
- Fix: In opendir(), copy only the PIDs from a local winpids object into a malloc'ed array and store that in `dir->__handle`. readdir() then reads the array, and closedir() frees it.
- Run: `./run fhandler-proc/dirhandles.c`
- Printed:

		BUG: readdir() in the child returns 0 processes, then errno 14 (Bad address), expected at least 6 and 0 / BUG: closedir() in the child broke 4 of its 100 pipes, expected 0 / BUG: 3 s after the death of a daemon, kill (pid, 0) returns 0, expected -1 and ESRCH. Everything is ok on Linux.

## /proc/cpuinfo: "cpu cores" is the number of threads on AMD CPUs with SMT

- Line 1175, medium, ran on Linux.
- Problem: For AMD CPUs with the CPUID leaf 0x8000001e, i.e. all Zen ones, the code sets siblings and cpu_cores to the same number, which counts threads. Commit 7a0496f78f60 removed the line that divided it by the threads per core. Programs that count the physical cores with this file get twice as many.
- Example: grep -m1 'cpu cores' /proc/cpuinfo on a Ryzen 9950X3D (16 cores, 32 threads). Actual: 32. Expected: 16, as on Linux.
- Fix: After cus is computed, set cpu_cores = siblings / cus, which is what the line removed by 7a0496f78f60 did with siblings >> ht_bits.
- Run: `cd fhandler-proc && g++ -w -fpermissive -I. cpuinfo-linux.cc -o cpuinfo-linux && ./cpuinfo-linux`
- Printed:

		BUG: "cpu cores" is 32, expected 16 (siblings: 32, expected 32). This is the function's unchanged CPUID code, copied into a Linux program, next to Linux's own file on the same computer, because the CPU of the VM has no SMT.

## /proc/cpuinfo: important flags are missing or misspelled, e.g. lm, pclmulqdq, avx512_vnni

- Line 1285, medium, ran on Windows.
- Problem: Several CPUID words are only evaluated for one vendor, although both set them. Intel CPUs never show syscall, nx, pdpe1gb, rdtscp, lm, abm, 3dnowprefetch and nonstop_tsc, and AMD CPUs never show umip, gfni, vaes, vpclmulqdq, rdpid, fsrm and most AVX-512 extensions (lines 1845 and 1890). Two names are wrong for both vendors: "pclmuldq" instead of "pclmulqdq" (line 1468) and "ds" instead of "dts" (line 1272).
- Example: grep -w pclmulqdq /proc/cpuinfo finds nothing on any CPU, grep -w lm nothing on an Intel CPU, and grep -w avx512_vnni nothing on a Zen 5 that has it. On Linux, each of them finds the flag.
- Fix: Remove the is_amd and is_intel conditions around the CPUID words 0x80000001 edx and ecx and 7 ecx and edx, since each bit is only set if the CPU has the feature, and correct the two names.
- Run: `./run fhandler-proc/flags.c`
- Printed:

		BUG: the CPU has, but /proc/cpuinfo doesn't show: pclmulqdq avx512vbmi umip avx512_vbmi2 gfni vaes vpclmulqdq avx512_vnni avx512_bitalg avx512_vpopcntdq rdpid fsrm, expected nothing. The Intel part ran only as a copy on Linux with a changed vendor name (./cpuinfo-linux intel): flags that only Linux shows: syscall nx pdpe1gb rdtscp lm abm 3dnowprefetch nonstop_tsc pclmulqdq flush_l1d

## /proc/swaps shows garbage entries if Windows has no page file

- Line 2286, medium, ran on Windows. The list has it at winsup/cygwin/sysconf.cc:948, because [that file](../sysconf/bugs.md) has the same bug.
- Problem: Without a page file, NtQuerySystemInformation (SystemPagefileInformation) succeeds and only sets TotalSize of the first entry to 0. format_proc_swaps() doesn't check that, and uses the other fields, which are uninitialized memory from malloc(): the name, the sizes, and the offset of the next entry. So it prints one or more entries with binary junk as the name, and can follow a wild offset.
- Example: cat /proc/swaps on a computer whose page file is turned off. Actual: a second line such as "P\377... file 0 3840 0". Expected: only the line with the titles.
- Fix: Enter the loop over the entries only if spi->TotalSize is not 0. The same check is needed in sysinfo().
- Also in: sysconf.cc
- Run: `./run fhandler-proc/noswap.c`
- Printed:

		BUG: used memory: open ("/proc/swaps") = 3, errno 0, 3 lines, expected only the line with the titles. The VM has a page file, so the program replaces its own copy of NtQuerySystemInformation() by one that behaves as Windows does without one. That behaviour is documented at PH_FIRST_PAGEFILE in phnative.h of System Informer.

## rewinddir() on /proc doesn't show processes started since opendir()

- Line 248, medium, ran on Windows. The list has it at winsup/cygwin/fhandler/virtual.cc:113, because [that file](../fhandler-virtual/bugs.md) has the same bug.
- Problem: The list of processes is made once in opendir(). fhandler_proc has no rewinddir() of its own, and the one in virtual.cc only sets the position to 0. So a program that keeps the DIR open and rewinds it for each look never sees a new process.
- Example: d = opendir ("/proc"); read it to the end; fork a child that sleeps; rewinddir (d); read again. Actual: the child's PID is missing. Expected: it is listed, as POSIX demands and Linux does.
- Fix: Add fhandler_proc::rewinddir(), which makes the list of processes anew and then calls fhandler_virtual::rewinddir().
- Run: `./run fhandler-proc/rewind.c`
- Printed:

		BUG: after rewinddir(), the new process is not listed, expected: listed

## open() of /proc directories and files with O_RDWR succeeds

- Line 321, low, ran on Windows.
- Problem: The checks for writing test flags & O_WRONLY, which is 1, but O_RDWR is 2. So only O_WRONLY is refused, and with O_RDWR even a directory can be opened. The error only comes later, from write(), as EACCES.
- Example: open ("/proc", O_RDWR) returns a descriptor, expected -1 and EISDIR. open ("/proc/meminfo", O_RDWR) returns one, too, expected EROFS as with O_WRONLY (Linux: EACCES).
- Fix: Test (flags & O_ACCMODE) != O_RDONLY in lines 321, 348 and 377, and in the same places of the other files.
- Also in: fhandler/process.cc, fhandler/procnet.cc, fhandler/procsysvipc.cc, fhandler/registry.cc, fhandler/cygdrive.cc, fhandler/dev.cc, fhandler/dev_disk.cc, fhandler/netdrive.cc
- Run: `./run fhandler-proc/rdwr.c`
- Printed:

		BUG: open ("/proc", O_RDWR) succeeds, expected EISDIR; write() then fails with Permission denied

## /proc/stat only shows the CPUs of one processor group, at most 64

- Line 544, low, only read the code.
- Problem: format_proc_stat() takes the number of CPUs from wincap.cpu_count (), which is dwNumberOfProcessors of GetSystemInfo(). That only counts the CPUs of the current processor group, and NtQuerySystemInformation (SystemProcessorPerformanceInformation) only tells about these, too. So with more than 64 logical CPUs, the lines of the others are missing, and the sums in the line "cpu" and "intr" lack them.
- Example: grep -c '^cpu[0-9]' /proc/stat with 128 logical CPUs. Actual: 64. Expected: 128, as nproc and /proc/cpuinfo say.
- Fix: Loop over `__get_group_count` () groups, and call NtQuerySystemInformationEx() with the number of the group as its input for each of them.
- Printed:

		Microsoft documents dwNumberOfProcessors as "the number of logical processors in the current group", a group has at most 64, and the loops in lines 554 and 565 end there. The VM only has 16 CPUs.

## /proc/uptime divides the idle time by the number of CPUs

- Line 515, low, ran on Windows.
- Problem: The second number of /proc/uptime is the idle time divided by the number of CPUs. Linux shows the sum over all CPUs, which is the same as the idle time in /proc/stat. A program that computes the load from it as on Linux gets a result that is wrong by the number of CPUs.
- Example: cat /proc/uptime on an idle computer with 16 CPUs, 1055 s after its start. Actual: idle time 891. Expected: about 14252, as in the line "cpu" of /proc/stat.
- Fix: Don't divide spi->IdleTime by wincap.cpu_count ().
- Run: `./run fhandler-proc/uptime.c`
- Printed:

		BUG: idle time of 16 CPUs in /proc/uptime: 891 s, expected about 14252 s as in /proc/stat (uptime: 1055 s). On Linux: ok: idle time of 32 CPUs in /proc/uptime: 3660201 s, expected about 3660201 s

## /proc accepts wrong spellings of a PID, such as /proc/+123 or /proc/4294967419

- Line 143, low, ran on Windows.
- Problem: get_proc_fhandler() converts the name with strtoul() and cuts the result to 32 bits. So leading zeros, blanks and signs are accepted, and so are numbers that are too large by a multiple of 2^32. They all lead to the directory of another name's process.
- Example: In the process 1990, stat ("/proc/4294969286") and stat ("/proc/01990") return 0. Expected: -1 and ENOENT, as on Linux.
- Fix: Return FH_NADA unless the first character is a digit from 1 to 9 and the unsigned long result is at most INT_MAX.
- Run: `./run fhandler-proc/pidname.c`
- Printed:

		BUG: stat ("/proc/4294969286") returns 0 in process 1990, expected -1 and ENOENT

## Files of /proc opened with O_APPEND are read from their end

- Line 391, low, ran on Windows.
- Problem: With O_APPEND, open() sets the read position to the end of the file. O_APPEND must only affect write(). So read() returns 0 at once, as if the file were empty.
- Example: fd = open ("/proc/meminfo", O_RDONLY | O_APPEND); read (fd, buf, 10) returns 0. Expected: 10, as on Linux.
- Fix: Always set position to 0, here and in the other files.
- Also in: fhandler/process.cc, fhandler/procnet.cc, fhandler/procsysvipc.cc, fhandler/registry.cc
- Run: `./run fhandler-proc/append.c`
- Printed:

		BUG: read() of /proc/meminfo, opened with O_APPEND, returns 0, expected 10

## st_nlink of /proc is too small by 2

- Line 219, low, ran on Windows.
- Problem: fstat() computes st_nlink from PROC_DIR_COUNT, which is 4, but /proc now has 6 directories besides those of the processes: net, registry, registry32, registry64, sys and sysvipc. A program that uses st_nlink - 2 as the number of subdirectories, as some file tree walkers do, would stop looking for directories too early.
- Example: stat ("/proc") with 2 processes: st_nlink is 8. Expected: 10, i.e. 2 + 6 + 2.
- Fix: Set PROC_DIR_COUNT to 6, or count the entries of type virt_directory in proc_tab, without "." and "..".
- Run: `./run fhandler-proc/nlink.c`
- Printed:

		BUG: st_nlink of /proc is 8, expected 10

## stat ("/proc/PID") reads behind the end of the path, so st_dev changes

- Line 154, low, ran on Windows.
- Problem: For a path that ends after the PID, the code increments the pointer past the terminating null byte and compares what follows with "fd/". The path is in a buffer that is reused, so there can be the rest of an earlier /proc/PID/fd/N. Then the directory gets the device type of a descriptor entry, and stat() returns another st_dev.
- Example: stat ("/proc/1208"), lstat ("/proc/1208/fd/0"), stat ("/proc/1208"). Actual: st_dev is 0xfe the first time and 0xfb the second time. Expected: the same value.
- Fix: Compare with "/fd/" at e instead of "fd/" at ++e, and check e[4] instead of e[3].
- Run: `./run fhandler-proc/stdev.c`
- Printed:

		BUG: st_dev of /proc/1208 is 0xfe, and after lstat ("/proc/1208/fd/0") 0xfb, expected the same

## What else was checked

I checked all of the file that is compiled for x86_64 and ran each /proc file in the VM; the fork has not changed this file, and upstream's current version is the same. These suspicions were wrong: /proc/locales has enough room (19 KB of 64), all its locales work, and names such as registry and registry32 don't get mixed up in the table search. I could not run a real computer with more than 64 CPUs, with an Intel CPU or without a page file, so these parts are emulated, copied to Linux or only read, as each bug says. Also seen outside this file: newlib/libc/locale/locale.c:709 tests val > 10 instead of val >= 10, so nl_langinfo (CODESET) returns "ISO-8859-0" for the locale lg_UG, and "cpuid level" in /proc/cpuinfo counts leaves on purpose, where Linux shows the highest one.
