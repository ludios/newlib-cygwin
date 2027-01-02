# Bugs found in winsup/cygwin/dll_init.cc

[README.md](../README.md) explains this.

## fork() loads LD_PRELOAD into the child as a linked DLL; nested forks then fail

- Line 863, high, ran on Windows.
- Problem: frok::child() in fork.cc calls ld_preload() while cygwin_finished_initializing is still false. If the program set LD_PRELOAD itself (setenv, or export in a shell), the DLL is new in the child, and dll_dllcrt0_1() records it as DLL_LINK and doesn't run its constructors. The next fork() of that child copies the DLL's data into a process that doesn't have it, so it always fails; if the DLL doesn't exist, the child dies at once with a fatal error.
- Example: bash -c 'export LD_PRELOAD=/bin/cygz.dll; x=$(echo $(echo nested))' prints "fork: retry: Resource temporarily unavailable" and keeps retrying; expected x=nested. In C: setenv ("LD_PRELOAD", "/bin/cygz.dll", 1), fork(), then fork() in the child returns -1 with EAGAIN.
- Fix: Remove the call of ld_preload() from frok::child() in fork.cc: load_after_fork() already reloads whatever was really preloaded. The program prints ok with a DLL changed this way.
- Run: `./run dll_init/preload.c`
- Printed:

		BUG: fork() in a child after setenv ("LD_PRELOAD"): Resource temporarily unavailable, expected success

## fork() while another thread is in dlopen() or dlclose() fails or hangs

- Line 313, high, ran on Windows.
- Problem: fork() neither takes the lock of the DLL list (dll_list::protect) nor is that lock NO_COPY. If another thread holds it at that moment, the child gets a locked copy and waits forever in alloc(), called by track_self(), while the parent sits in fork() for up to 5 minutes, where SIGKILL doesn't end it either. Also, alloc() fills nt_max_path_buffer before it takes the lock, and fork.cc keeps the name of the program for CreateProcessW() in that same buffer, so fork() tries to start the DLL and fails with EACCES or ENOEXEC.
- Example: One thread loops over dlopen ("/bin/cygz.dll") and dlclose(), another over fork(). About 3% of the fork()s fail with "Permission denied", and after some hundred forks one hangs; expected: all succeed.
- Fix: In dofork() (fork.cc), hold dlls.guard() in the parent from before topsort() until grouped.parent() has returned; make dll_list::protect NO_COPY; and in alloc() take the guard before filling the buffer. With these changes, 0 of 9000 fork()s failed or hung.
- Run: `T=90 ./run dll_init/race.c`
- Printed:

		BUG: 6 of 195 fork()s failed (Permission denied), expected 0 / BUG: 1 fork()s hung for more than 10 s, also after SIGKILL, expected 0 (gdb showed the child in muto::acquire <- dll_list::alloc <- track_self <- load_after_fork)

## fork() crashes the process after dlclose() of a Windows DLL

- Line 579, high, ran on Windows.
- Problem: dlclose() calls detach() to take a DLL that isn't a Cygwin DLL (DLL_NATIVE) out of the list. But detach() calls find() without from_dlfcn, which skips DLL_NATIVE, so the entry stays although the DLL is gone. The next fork() reads the import table of the unmapped DLL in populate_deps() and gets SIGSEGV; if something else is mapped there by then, the child loads the closed DLL again, and fork() can fail.
- Example: void `*h` = dlopen ("/cygdrive/c/Windows/System32/version.dll", RTLD_NOW); dlclose (h); fork (); kills the process with SIGSEGV; expected: fork() succeeds.
- Fix: Call find (retaddr, true) in detach(). The program prints ok with this change.
- Run: `./run dll_init/native_dlclose.c`
- Printed:

		BUG: fork() after dlclose() of version.dll: killed by signal 11, expected success

## dlopen() of a second Windows DLL with the same file name ends the process

- Line 321, medium, ran on Windows. The list has it at winsup/cygwin/dlfcn.cc:296, because [that file](../dlfcn/bugs.md) has the same bug.
- Problem: For DLL_NATIVE, alloc() looks for an existing entry by file name only, without the directory. If a loaded DLL has the same name, alloc() thinks that it is in a forked child whose DLL landed at a wrong address, and calls child_info_fork::abort(), which terminates the process. The exit status is 0, so nobody notices the failure.
- Example: dlopen ("./a/same.dll", RTLD_NOW); dlopen ("./b/same.dll", RTLD_NOW); with two Windows DLLs: the second call ends the process with status 0; expected: a second handle.
- Fix: In alloc(), look for a DLL_NATIVE entry by its handle (find (h, true)) instead of find_by_modname(). It is never called for DLL_NATIVE in a forked child. The program prints ok with this change.
- Run: `./run dll_init/native_samename.c`
- Printed:

		BUG: dlopen() of a/same.dll and b/same.dll: wait status 0, expected 0x2a00

## fork() always fails in programs whose path is longer than 260 characters

- Line 122, medium, ran on Windows.
- Problem: form_shortname() always removes the prefix `\\?\`, even if the rest is too long for Windows without it. fork() passes the result for the program itself to CreateProcessW(), which then doesn't find it. For names that are neither X:\ nor UNC, such as `\\?\Volume{...}\x.dll`, it returns an empty string, so fork() also fails after LoadLibraryW() of such a DLL.
- Example: Copy any program that calls fork() into a directory such that its path has about 300 characters, and run it: fork() returns -1 with ENOENT; expected success, as with a path of 184 characters.
- Fix: In form_shortname(), keep the name as `\\?\`... if it has MAX_PATH characters or more, or if neither X: nor UNC\ follows the prefix. The program prints ok with this change.
- Run: `./run dll_init/longpath.c`
- Printed:

		BUG: fork() in a program with a path of 319 characters: No such file or directory, expected success

## fork() fails if a program loads a DLL with the file name of a linked one

- Line 279, medium, ran on Windows.
- Problem: In a forked child, alloc() finds the entry of a linked DLL with find_by_modname(), which compares only the file name and also returns DLLs that were loaded with dlopen(). topsort() puts those first, unless they depend on the linked one. So the linked DLL is compared with the address of the other one, and the child aborts with "Loaded to different address".
- Example: A program that is linked with cygstdc++-6.dll calls dlopen ("./a/cygstdc++-6.dll", RTLD_NOW), which is a different DLL, and then fork(): always -1 with EAGAIN; expected success, as before the dlopen().
- Fix: When alloc() calls find_by_modname() for DLL_LINK or DLL_SELF, only accept entries of the same type. The program prints ok with this change.
- Run: `./run dll_init/linked_samename.cc`
- Printed:

		BUG: fork() after dlopen(): Resource temporarily unavailable, expected success

## fork() always fails if two relocated DLLs need a retry in load_after_fork_impl()

- Line 747, medium, ran on Windows.
- Problem: The child reserves the address of each dlopen()ed DLL and frees that reservation just before it loads the DLL. If a DLL lands at a wrong address, the function calls itself with retries + 1, and from then on "if (!retries && ...)" also skips freeing the reservations of all DLLs that follow in the list. So the next relocated DLL can never get its address, because Cygwin itself still blocks it, and after 6 attempts the child gives up and recommends rebaseall.
- Example: dlopen() three copies of cygstdc++-6.dll under different names, so that Windows relocates two of them, then fork(): -1 with EAGAIN every time. With one relocated copy, fork() always works.
- Fix: Skip VirtualFree() only for the DLL that is being retried: remember dll `*retried` = retries ? d : NULL before the loop, and test d != retried instead of !retries. With this, fork() works even with 14 relocated copies.
- Run: `./run dll_init/two_relocated.c`
- Printed:

		BUG: with 2 relocated DLLs, 5 of 5 fork()s failed, expected 0

## dlopen() of Windows DLLs in several threads can end the process

- Line 306, low, ran on Windows.
- Problem: alloc() builds the path in a static buffer, before it takes the lock, because it expects to run under the loader lock. But dlopen() calls it directly for Windows DLLs, without that lock, so two threads can overwrite each other's path. Then an entry gets the wrong name, and a later dlopen() of the DLL with that name terminates the process, with exit status 0. Also, if several threads load the same Windows DLL at once, the second alloc() doesn't count its reference, so that one dlclose() fails later.
- Example: 40 threads each call dlopen() for 8 different copies of version.dll: in about 1 of 130 runs, more if the machine is busy, the process ends in dlopen() with "Loaded to different address"; expected: all calls succeed.
- Fix: In alloc(), use a buffer of its own (tmp_pathbuf) for DLL_NATIVE, look for the entry by its handle while holding the guard, and increment its count if it is there. With the separate buffer and the search by handle, an earlier version of the program had no failures in 40 runs.
- Run: `T=110 ./run dll_init/native_threads.c`
- Printed:

		BUG: 1 of 38 processes died in dlopen(), expected 0

## fork() fails if Windows had to relocate a native DLL without ASLR

- Line 811, low, ran on Windows.
- Problem: Since 3.6.1, a child reloads Windows DLLs that the parent opened with dlopen(), and aborts if one lands at another address. Unlike for Cygwin DLLs, it neither reserves the address nor retries, and topsort() even reverses the order of these DLLs, so the second one takes the address of the first. The comment in dlfcn.cc says "Don't care where they are loaded to".
- Example: dlopen() two Windows DLLs without DYNAMIC_BASE that prefer the same address, then fork(): it mostly returns -1 with EAGAIN; expected success, as with only the first of them.
- Fix: Keep these DLLs in the order in which they were loaded, and use the same reservation and retries as for DLL_LOAD; or at least don't abort for DLL_NATIVE if the address differs. I didn't try either.
- Run: `./run dll_init/native_relocated.c`
- Printed:

		BUG: with 1 relocated DLLs, 3 of 5 fork()s failed, expected 0

## dlopen() and dlclose() misbehave in child handlers of pthread_atfork()

- Line 208, low, ran on Windows.
- Problem: dofork() in fork.cc runs the child handlers before it sets `__in_forkee` to FORKED. So dll::init() still thinks that the DLL is being reloaded and doesn't run its constructors, and detach() returns at once and leaves the unloaded DLL in the list. The next fork() of the child then crashes in topsort().
- Example: A child handler calls dlopen ("/bin/cygstdc++-6.dll"): std::cout stays uninitialized. A child handler calls dlclose() on a DLL that the parent opened: the next fork() or `_Fork()` in the child dies of SIGSEGV. Both work on Linux.
- Fix: In dofork() (fork.cc), set `__in_forkee` = FORKED before calling pthread::atforkchild(). The program prints ok with this change.
- Run: `./run dll_init/atfork.c`
- Printed:

		BUG: _Fork() after dlclose() in an atfork handler: wait status 0xb, expected 0 / BUG: dlopen() in an atfork handler: std::cout uninitialized, expected initialized

## fork() crashes after dlclose() if DllMain() returned FALSE for DLL_PROCESS_DETACH

- Line 579, low, ran on Windows.
- Problem: Windows ignores what DllMain() returns for DLL_PROCESS_DETACH. But `_cygwin_dll_entry()` in include/cygwin/cygwin_dll.h only calls cygwin_detach_dll() if it was nonzero. Otherwise the destructors don't run, the unloaded DLL stays in the list, and the next fork() reads unmapped memory in populate_deps().
- Example: A Cygwin DLL with "DllMain (...) { return reason == DLL_PROCESS_ATTACH; }": dlopen(), dlclose(), fork() kills the process with SIGSEGV; expected: the destructor runs and fork() succeeds.
- Fix: In include/cygwin/cygwin_dll.h, call cygwin_detach_dll() for DLL_PROCESS_DETACH whatever Entry() returns. DLLs must be linked again to get the fix.
- Run: `./run -d dll_init/dllsrc/detach0.c && ./run dll_init/detach0.c`
- Printed:

		BUG: fork() after dlclose() of detach0.dll: wait status 0xb, expected 0

## In a forked child, dlclose() doesn't unload the DLLs that a DLL depends on

- Line 807, low, ran on Windows.
- Problem: load_after_fork_impl() calls LoadLibraryW() once for every DLL in the list, also for those with count 0, which the parent only has because another DLL needs them. So in the child they have one reference too many. After dlclose() of the DLL that needs them, they stay loaded, their destructors only run at exit, and a later dlopen() finds their old data instead of initializing them again.
- Example: dlopen ("cygreadline7.dll"), which needs cygncursesw-10.dll, then fork() and dlclose(): in the parent, both are unloaded; in the child, cygncursesw-10.dll stays loaded.
- Fix: After all DLLs are loaded, call FreeLibrary() once for each DLL_LOAD entry with count 0 that another loaded DLL imports. DLLs from LD_PRELOAD or a direct LoadLibrary() also have count 0, but must keep their reference. Not tried.
- Run: `./run dll_init/child_dep.c`
- Printed:

		BUG: cygncursesw-10.dll still loaded after dlclose() in the child, expected unloaded

## What else was checked

I read all of dll_init.cc with its header, dlfcn.cc, fork.cc, sync.cc, forkable.cc and the startup code of DLLs; every bug above ran with the unchanged DLL, and I tried fixes in a changed DLL for all but the last two and the relocated native DLLs. These suspicions were wrong: `_exit()` running destructors of DLLs, a stale entry after DllMain() fails on attach, DLLs in long paths, and the 64K rounding in reserve_at(), which seems unreachable because Windows picks the lowest free address. I skipped that constructors of Cygwin DLLs don't run if a Windows program loads cygwin1.dll dynamically (dll_dllcrt0(), line 841), because commit 5025bf330bc3 made it so on purpose. While testing I also saw that dlopen() with RTLD_NOLOAD loads a DLL that isn't loaded yet; that is a bug in dlfcn.cc, line 268.
