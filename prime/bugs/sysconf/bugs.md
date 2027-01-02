# Bugs found in winsup/cygwin/sysconf.cc

[README.md](../README.md) explains this.

## sysinfo() returns a random freeswap if Windows has no page file

- Line 948, medium, ran on Windows.
- Problem: Without a page file, the SystemPagefileInformation query succeeds with a returned length of 0, and the kernel only sets NextEntryOffset and CurrentSize to 0. sysinfo() never looks at the length and still reads TotalUsed from the block, which comes from malloc() and isn't initialized. So freeswap is 0 minus garbage, often thousands of GB, while totalswap is 0; /proc/meminfo, and so free, show the same.
- Example: Turn off the page file, then call sysinfo (&si), or run `grep Swap /proc/meminfo`. Actual: totalswap 0, freeswap e.g. 2967779758 pages (SwapFree 11871119032 kB). Expected: 0 and 0.
- Fix: After a successful query, treat a returned length (sizeof_spi) of 0 as no page file, and leave totalswap and freeswap at 0.
- Also in: fhandler/proc.cc
- Run: `./run sysconf/nopagefile.c`
- Printed:

		BUG: without a page file, totalswap is 0 and freeswap is 2967779758 pages (11321 GB), expected 0 and 0. The VM has a page file, so the program replaces NtQuerySystemInformation in its own process (the DLL is unchanged) with a function that does what MmGetPageFileInformation does in the disassembled ntoskrnl.exe of the VM (build 26300) if there is no page file.

## sysconf (`_SC_NPROCESSORS_ONLN`) is wrong if the processor groups differ in size

- Line 65, medium, ran on Windows.
- Problem: The loop over the processor groups always reads GroupInfo[0] instead of GroupInfo[i], so the result is the size of group 0 times the number of groups. The loop also runs to MaximumGroupCount, although the kernel only fills in ActiveGroupCount entries, so a possible but inactive group counts like group 0. `_SC_NPROCESSORS_CONF`, get_nprocs() and get_nprocs_conf() use the same loop.
- Example: On a computer whose CPUs Windows splits into groups of 64 and 48 (reported for the 56-core Xeon w9-3495X), sysconf (`_SC_NPROCESSORS_ONLN`) returns 128, expected 112. With groups of 20 and 60 (Microsoft describes 60 + 20 for 80 CPUs, in either order) it returns 40, expected 80.
- Fix: Loop over ActiveGroupCount and add up GroupInfo[i]. In miscfuncs.cc, `__get_cpus_per_group()` also takes the size of group 0 for all groups, which sched.cc relies on; it should use the largest group.
- Also in: miscfuncs.cc
- Run: `./run sysconf/nproc_groups.c`
- Printed:

		BUG: groups of 64 and 48 CPUs: _SC_NPROCESSORS_ONLN is 128, _SC_NPROCESSORS_CONF is 128, get_nprocs() is 128, expected 112. The VM has only one group, so the program replaces GetLogicalProcessorInformationEx in its own process with one that reports such groups; the DLL is unchanged.

## sysconf (`_SC_LEVEL3_CACHE_SIZE`) is several times too large on AMD CPUs with several L3 caches

- Line 448, medium, ran on Linux.
- Problem: get_cpu_cache_amd() takes the L3 size from CPUID leaf 0x80000006, which gives the total for the whole processor. Ryzen CPUs with two CCDs, Threadripper and EPYC have several L3 caches, and a core can only use its own. glibc uses leaf 0x8000001D, which describes one cache, and the Intel code in this file also returns the size of one cache.
- Example: On a Ryzen 9 9950X3D, `getconf LEVEL3_CACHE_SIZE`: Cygwin's calculation gives 192 MB on the cores with the 96 MB cache and 64 MB on those with the 32 MB cache. Expected, as on Linux: 96 MB and 32 MB. /proc/cpuinfo prints the same value as "cache size".
- Fix: If the highest extended leaf is at least 0x8000001D, compute the L3 size and associativity from subleaf 3 of that leaf, as get_cpu_cache_intel_cpuid4() does for leaf 4, if that subleaf describes a cache.
- Run: `gcc -D_GNU_SOURCE -o /tmp/l3_amd sysconf/l3_amd.c && taskset -c 8 /tmp/l3_amd`
- Printed:

		BUG: _SC_LEVEL3_CACHE_SIZE of Cygwin is 65536 KB, but an L3 cache has 32768 KB, and sysconf() here says 32768 KB. The program has a copy of Cygwin's calculation; on the VM it prints ok, because the virtual CPU reports only one L3 cache of 16 MB.

## confstr() crashes if the buffer is NULL but the length isn't 0

- Line 847, low, ran on Windows.
- Problem: confstr() only checks that len isn't 0 before it writes to buf. glibc, whose manual page says that the string is copied if buf is not NULL and len is not zero, just returns the length in this case.
- Example: confstr (`_CS_PATH`, NULL, 100) ends the process with SIGSEGV. Expected, as on Linux: it returns the length of the string with its NUL, which is 14 on Cygwin.
- Fix: Change the condition to `if (csa[in].l && len && buf)`.
- Run: `./run sysconf/confstr_null.c`
- Printed:

		BUG: confstr (_CS_PATH, NULL, 100) crashes with signal 11, expected the length of the string (the same program prints ok on Linux)

## What else was checked

I read the whole file with its helpers and callers, compared the tables with the headers, and checked many of the advertised limits on Windows (keys, timers, semaphores, symlinks, iovecs, descriptors, stack size, message queues), which were all right, as were the page counts, the uptime and confstr() with short buffers. The fork hasn't changed this file, and upstream's main of today has the same code. Two of the bugs need a computer that the VM isn't (no page file, several processor groups), so their programs replace one Windows function in their own process, according to what the disassembled kernel does; I couldn't find out how often Windows really has more possible than active groups. I left out that sysinfo() crashes instead of returning EFAULT for an invalid pointer other than NULL, because only a broken program does that, and that Intel L4 caches are reported as 0.
