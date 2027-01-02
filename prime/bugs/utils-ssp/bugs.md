# Bugs found in winsup/utils/ssp.c

[README.md](../README.md) explains this.

## ssp ends every Cygwin program while it starts, and any program at its first exception

- Line 643, high, ran on Windows.
- Problem: On x86_64, run_program() sets running = 0 for every exception that isn't a breakpoint or a single step, even for a first-chance exception that the program handles itself. ssp then writes its files and exits, and Windows ends the debugged program with it. Cygwin raises such an exception (0x406D1388, to name its signal thread) at each start under a debugger, so no Cygwin program ever gets to main(), and C++ exceptions or Cygwin's own handled faults would do the same.
- Example: ssp -d 0x100401000 0x100402000 "echo hi" prints only "total cycles: 1, counted cycles: 0". Expected: echo also prints hi.
- Fix: Do on x86_64 what the code for AArch64 already does: set running = 0 only if event.u.Exception.dwFirstChance is 0. With that change, a Cygwin program with a thread, a signal and a fork() ran to its end under ssp.
- Run: `CC_ARGS="-nostdlib -Wl,--entry=start -lkernel32 -luser32" ./run utils-ssp/native.c && ./run utils-ssp/exception.sh`
- Printed:

		BUG: "echo hi" printed nothing, expected hi. ssp printed: total cycles: 1, counted cycles: 0

## ssp -s makes each new thread start one byte too late, which crashes the program

- Line 534, high, ran on Windows.
- Problem: With -s, ssp puts an INT3 on the first byte of each new thread's function, and has to set Rip back by 1 when it is hit. It only does so if (!rv), but rv is the result of GetThreadContext(), which is nonzero on success, so the thread goes on at the second byte of its first instruction. Two lines below, ReadProcessMemory() gets &rv both as the buffer and as the number of bytes read, so the saved return address is always 8.
- Example: ssp -d -s 0x100401000 0x100402000 PROGRAM, where PROGRAM says "ssp on" and starts a thread whose function begins with "push %rbp". The push is skipped and the program crashes when the function returns. Expected: the thread returns 5, as without -s.
- Fix: Test if (rv) instead of if (!rv) before SetThreadContext(); with that, the thread returned 5. Read the return address into a variable of its own. The block "if (!rv)" after the inner switch has the same wrong test and never runs.
- Run: `CC_ARGS="-nostdlib -Wl,--entry=start -lkernel32 -luser32" ./run utils-ssp/native.c && ./run utils-ssp/thread.sh`
- Printed:

		BUG: ssp -d -s: the program crashed in its thread, expected "the thread returned 5" (the trace shows steps at ...1012, ...1012, ...1016, but "push %rbp" at ...1012 should be followed by ...1013)

## ssp's counters have 16 bits and wrap around, so hot loops seem to cost nothing

- Line 626, high, ran on Windows.
- Problem: hits[] has 16-bit counters, one per 2 bytes of code, and each executed instruction adds 1 without a check. An instruction that runs 65536 times is back at 0. So gmon.out, and the "counted cycles" that ssp prints, are far too small exactly for the hottest code, without a warning.
- Example: Profile a loop of two instructions that runs 65636 times. ssp prints "total cycles: 132504, counted cycles: 205", and gprof shows 200 instructions for the loop. Expected: at least 131272 counted cycles.
- Fix: The format of gmon.out only has 16 bits per counter. So count in 32 or 64 bits, and when writing the file, scale all counters down if one doesn't fit, and say so. At the very least, stop at 65535 and print a warning.
- Run: `CC_ARGS="-nostdlib -Wl,--entry=start -lkernel32 -luser32" ./run utils-ssp/native.c && T=250 ./run utils-ssp/loop.sh`
- Printed:

		BUG: total cycles: 132504, counted cycles: 205, expected at least 131272 counted cycles

## ssp counts nothing in cygwin1.dll or other DLLs with the addresses that objdump prints

- Line 625, medium, ran on Windows.
- Problem: The manual says to take low_pc and high_pc from "objdump -h cygwin1.dll". But since commit 943433b00cac (2022), Windows loads cygwin1.dll at another address (ASLR), as it does with its own DLLs, and ssp compares the addresses without correcting them. With the real addresses, gprof can't match gmon.out with the symbols of the DLL, so the documented main use doesn't work either way.
- Example: ssp -d -l with the range of .text of user32.dll from objdump, and a program that calls wsprintfA() while ssp is on. "counted cycles: 0", although ssp's own table shows 328 steps in USER32.dll. cygwin1.dll has .text at 0x180041000 according to objdump, but is loaded at 0x7FFB4A520000.
- Fix: On LOAD_DLL_DEBUG_EVENT, read the preferred ImageBase from the DLL's file (hFile of the event) and remember its difference to lpBaseOfDll. Subtract it from addresses in that DLL before comparing them with low_pc and high_pc and storing call edges.
- Run: `CC_ARGS="-nostdlib -Wl,--entry=start -lkernel32 -luser32" ./run utils-ssp/native.c && ./run utils-ssp/aslr.sh`
- Printed:

		BUG: counted cycles: 0, but 328 steps were in user32.dll:     328  20%       0   0% 00007ffb8eb90000 c:\WINDOWS\System32\USER32.dll

## ssp ignores the arguments of the command, and can't run a POSIX path

- Line 1048, medium, ran on Windows.
- Problem: The usage text says "ssp [options] low_pc high_pc command...", but main() only passes argv[optind] to CreateProcess(). All further arguments are dropped without a message. The name isn't converted to a Windows path either, so an absolute POSIX path fails. profiler, the similar tool, does both right.
- Example: ssp -d 0x100401000 0x100402000 ./native.exe one two runs native.exe without arguments; expected: with "one two". ssp -d 0x100401000 0x100402000 /test/native.exe fails with "Can't create process: error 2", although the file exists.
- Fix: Build the command line from all of argv + optind, with quoting, and convert the program's name if it contains a slash, as create_child() in profiler.cc does with make_command_line() and cygpath(). Keep a single argument with spaces working as a whole command line, because that is the only way to pass arguments today.
- Run: `CC_ARGS="-nostdlib -Wl,--entry=start -lkernel32 -luser32" ./run utils-ssp/native.c && ./run utils-ssp/args.sh`
- Printed:

		BUG: the program printed "no arguments", expected "arguments: one two"

## Programs run by ssp don't get the environment variables

- Line 402, medium, ran on Windows.
- Problem: Cygwin gives a Cygwin program such as ssp a Windows environment with only a few variables (PATH, SYSTEMROOT, WINDIR ...), and keeps the rest to itself. ssp calls CreateProcess() directly, so its child only inherits these few. Exported variables, and also TEMP and USERPROFILE, are missing.
- Example: export SSPTEST=1; ssp -d 0x100401000 0x100402000 "./native.exe env" prints "SSPTEST isn't set". Without ssp, the same program prints "SSPTEST is set".
- Fix: Call cygwin_internal (CW_SYNC_WINENV) before CreateProcess(), as winsup/doc/setup-env.xml describes.
- Also in: utils/profiler.cc
- Run: `CC_ARGS="-nostdlib -Wl,--entry=start -lkernel32 -luser32" ./run utils-ssp/native.c && ./run utils-ssp/env.sh`
- Printed:

		BUG: with ssp: SSPTEST isn't set, expected: SSPTEST is set

## ssp crashes when a program loads DLLs more than about 99 times

- Line 754, medium, ran on Windows.
- Problem: dll_info[] has 100 entries, and LOAD_DLL_DEBUG_EVENT adds one without checking num_dlls. UNLOAD_DLL_DEBUG_EVENT removes none, so loading the same DLL repeatedly fills the table, too. The next entry overwrites num_active_threads with half of an address, and ssp crashes, which also ends the program.
- Example: A program that calls LoadLibrary ("version.dll") and FreeLibrary() 120 times in a loop, or a big program that uses 100 DLLs. ssp gets SIGSEGV and writes no gmon.out. Expected: a normal end with "total cycles: ...".
- Fix: Let dll_info[] grow with realloc(). On UNLOAD_DLL_DEBUG_EVENT, mark the entry as unloaded, so that it no longer gets new steps, and use it again if the same DLL comes back at the same address.
- Run: `CC_ARGS="-nostdlib -Wl,--entry=start -lkernel32 -luser32" ./run utils-ssp/native.c && ./run utils-ssp/dlls.sh`
- Printed:

		BUG: ssp crashed when the program loaded and unloaded a DLL 120 times (gdb: Thread 1 "ssp" received signal SIGSEGV, Segmentation fault.)

## ssp crashes when a program has more than 100 threads at once

- Line 492, medium, ran on Windows.
- Problem: The four tables of threads have 100 entries, and CREATE_THREAD_DEBUG_EVENT writes to them without checking num_active_threads. In the real ssp.exe, the ID of the 101st thread overwrites verbose, and those after it overwrite dll_counts, trace_all_threads, trace_console and tracing_enabled. The handles overwrite the IDs of the first threads.
- Example: A program with 120 threads that wait at the same time. ssp suddenly prints verbose messages without -v, then crashes and writes no gmon.out. Expected: a normal end with "total cycles: ...".
- Fix: Put the four values into one struct per thread, and let the table grow with realloc(). That also makes the next bug easy to fix.
- Run: `CC_ARGS="-nostdlib -Wl,--entry=start -lkernel32 -luser32" ./run utils-ssp/native.c && ./run utils-ssp/threads.sh`
- Printed:

		BUG: ssp crashed when the program had 120 threads (gdb: Thread 1 "ssp" received signal SIGSEGV, Segmentation fault.)

## After a thread ends, ssp stops profiling later threads, or profiles wrong ones

- Line 512, medium, ran on Windows.
- Problem: On EXIT_THREAD_DEBUG_EVENT, ssp moves the remaining entries of active_thread_ids[] and active_threads[] down, but not those of thread_step_flags[] and thread_return_address[]. So each later thread gets the flag of the thread before it, and a new thread can get the old flag of another one. Part of the profile is missing, without a message.
- Example: Thread 1 only waits. Thread 2 says "ssp on" and calls a function 50 times. Thread 1 ends, and thread 2 calls it 50 times again. gmon.out has 50 calls, expected 100.
- Fix: Move thread_step_flags[] and thread_return_address[] in the same loop, and always set thread_step_flags[] for a new thread, to 0 if it isn't traced.
- Run: `CC_ARGS="-nostdlib -Wl,--entry=start -lkernel32 -luser32" ./run utils-ssp/native.c && ./run utils-ssp/late.sh`
- Printed:

		BUG: ssp counted 50 calls, expected 100

## ssp loses most function calls when it steps several threads at once

- Line 583, medium, ran on Windows.
- Problem: ssp recognizes a call by comparing pc and sp with last_pc and last_sp, but there is only one such pair for all threads. If a step of another thread comes between the call instruction and the first instruction of the function, the call isn't counted. So the "calls" and "ms/call" of gprof are wrong with -s, or if several threads say "ssp on".
- Example: Two threads say "ssp on" and call the same function 200 times each. gmon.out had 129, 212 and 293 calls in three runs, expected 400. With 400 calls in one thread, all are counted.
- Fix: Keep last_pc and last_sp for each thread, next to thread_step_flags[].
- Run: `CC_ARGS="-nostdlib -Wl,--entry=start -lkernel32 -luser32" ./run utils-ssp/native.c && T=100 ./run utils-ssp/calls.sh`
- Printed:

		BUG: two threads: ssp counted 129 calls, expected 400

## If high_pc - low_pc is odd, gprof can't read the calls in ssp's gmon.out

- Line 1058, medium, ran on Windows.
- Problem: gmon.out must contain whole 16-bit counters, and the calls follow them. main() writes exactly high_pc - low_pc bytes of counters. If that is odd, gprof reads half a counter less, so it reads all calls from a wrong offset and shows none of them.
- Example: ssp with a range of 33 bytes around a function that gets called 400 times, e.g. from the addresses of two symbols, as functions can end at odd addresses. gprof -q shows no calls. With 32 bytes, it shows 400/401.
- Fix: Round the range up to an even number before the malloc(), e.g. high_pc += (high_pc - low_pc) & 1.
- Run: `CC_ARGS="-nostdlib -Wl,--entry=start -lkernel32 -luser32" ./run utils-ssp/native.c && ./run utils-ssp/odd.sh`
- Printed:

		BUG: range of 33 bytes: gprof shows no calls of called(), expected 400

## ssp crashes at the end if it can't create gmon.out

- Line 1056, low, ran on Windows.
- Problem: main() doesn't check the result of fopen ("gmon.out", "wb"), and passes NULL to fwrite(). So after a run that may have taken many minutes, ssp crashes without saying why, and doesn't print the table of -l either.
- Example: Run ssp -l in a directory without write permission. SIGSEGV after "total cycles: ...". Expected: an error message such as "gmon.out: Permission denied", and the table of DLLs.
- Fix: Open gmon.out before running the program, and exit with perror() if that fails.
- Run: `CC_ARGS="-nostdlib -Wl,--entry=start -lkernel32 -luser32" ./run utils-ssp/native.c && ./run utils-ssp/readonly.sh`
- Printed:

		BUG: ssp crashed before it printed the table of DLLs, without a message (gdb: Thread 1 "ssp" received signal SIGSEGV, Segmentation fault.)

## ssp -l and -v show some DLLs without a name

- Line 735, low, ran on Windows.
- Problem: ssp always reads 1024 bytes for the name of a DLL. If less than that is readable behind the name, ReadProcessMemory() fails and the name stays empty. The loop that should remove the directory also walks over the UTF-16 name byte by byte: it stops after the first character, so normal names keep their full path, and if the first character is a backslash, the name becomes empty.
- Example: ssp -d -v ... "echo hi" often prints "load dll 00007ffb8df40000: " without a name (sechost.dll). A DLL loaded as `\\?\C:\Windows\System32\version.dll` or from `\\server\share` never has a name.
- Fix: If the read fails, read again only up to the end of the page. Treat dll_name as an array of WCHAR when looking for the last backslash and the end.
- Run: `CC_ARGS="-nostdlib -Wl,--entry=start -lkernel32 -luser32" ./run utils-ssp/native.c && T=100 ./run utils-ssp/names.sh`
- Printed:

		BUG: version.dll has no name (and in 15 runs of "echo hi": 14 load dll 00007ffb8df40000: )

## ssp -l prints wrong percentages after more than 42949672 steps

- Line 1087, low, ran on Windows.
- Problem: pcount * 100 and scount * 100 are computed with 32 bits. They overflow above 21474836 steps, which is undefined, and above 42949672 steps the printed percentage is wrong. Profiling a whole program can take that many steps.
- Example: 50002412 of about 50 million steps in one module are shown as 14%, expected 99%.
- Fix: Multiply with 100LL in both places, and cast the result to int for %3d.
- Run: `CC_ARGS="-nostdlib -Wl,--entry=start -lkernel32 -luser32" ./run utils-ssp/native.c && ./run -p utils-ssp/ssp-symbols.exe && ./run utils-ssp/percent.sh`
- Printed:

		BUG: 50002412  14%       0   0% 0000000000000000 ./native.exe calls1, expected 99% (real ssp.exe, but gdb added 50 million to both counters at the end, because so many steps would take hours in the VM)

## What else was checked

I read all of ssp.c, which is the same in the fork and in upstream's main of today, and ran the unchanged ssp.exe for each bug; most scripts run native.c, a small Windows program, because ssp ends Cygwin's own programs while they start. These suspicions were wrong or harmless: dll_name[rv] = 0 writes one byte past the array, but only into hdr, which is filled in later; the format of the calls in gmon.out is right for 64 bits; and duplicate breakpoints do no harm. I left out small things that nobody will notice, such as file handles of debug events that are never closed. I didn't test what -l shows if another DLL is loaded at the address of an unloaded one; the code suggests that its steps can go to the old name.
