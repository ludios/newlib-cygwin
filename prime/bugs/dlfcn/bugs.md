# Bugs found in winsup/cygwin/dlfcn.cc

[README.md](../README.md) explains this.

## dlsym(RTLD_DEFAULT) returns functions of ntdll.dll and KERNELBASE.dll instead of those of cygwin1.dll

- Line 331, high, ran on Windows.
- Problem: dlsym() asks the modules in the order in which Windows loaded them, so ntdll.dll, kernel32.dll and KERNELBASE.dll come before cygwin1.dll. They export strtol, strtoul, atol, labs, sprintf, sscanf, qsort, mbstowcs, wcstombs, longjmp, exit, time and many more C functions. These have a 32-bit long, and exit() of KERNELBASE.dll is not Cygwin's exit().
- Example: dlsym (RTLD_DEFAULT, "strtol") called with ("5000000000", NULL, 10) returns 2147483647. Expected: 5000000000, as with a direct call and on Linux.
- Fix: Go through the modules twice: first only those that dlls.find (module, true) knows (the program, cygwin1.dll and other Cygwin DLLs), then all of them. (Tried.)
- Run: `./run dlfcn/default_ntdll.c`
- Printed:

		BUG: strtol ("5000000000") from dlsym (RTLD_DEFAULT) returned 2147483647, expected 5000000000

## After dlopen() and dlclose() of a Windows DLL, fork() crashes the calling process

- Line 367, high, ran on Windows. The list has it at winsup/cygwin/dll_init.cc:579, because [that file](../dll_init/bugs.md) has the same bug.
- Problem: dlclose() calls dlls.detach() to remove the record of a DLL that isn't a Cygwin DLL, but detach() in dll_init.cc calls find() without from_dlfcn, which skips such DLLs, so the record stays. The next fork() reads the headers of the unloaded DLL in populate_deps() and gets SIGSEGV. If another DLL gets the same address later, it is taken for the old one.
- Example: dlopen ("/cygdrive/c/Windows/System32/version.dll", RTLD_LAZY), dlclose(), fork(): the process dies with SIGSEGV. Expected: fork() works.
- Fix: In dll_init.cc, give dll_list::detach() a from_dlfcn argument that it passes to find(), and let dlclose() pass true. (Tried.)
- Run: `./run dlfcn/native_close.c`
- Printed:

		BUG: dlopen(), dlclose(), fork(): wait status 0xb, expected 0x2a00

## dlopen() of a second Windows DLL with the same file name kills the process

- Line 296, high, ran on Windows.
- Problem: For a DLL that isn't a Cygwin DLL, dlopen() calls dlls.alloc(), which looks for an existing record by file name only, without the directory. If it finds one with another handle, it believes that it is in a forked child and calls fork_info->abort(), which ends the process, here even with exit status 0. Because records stay after dlclose() (see the bug above), loading the same DLL again at another address ends the process, too.
- Example: dlopen ("a/plugin.dll"), then dlopen ("b/plugin.dll"), both Windows DLLs: the process ends with "child_info_fork::abort: ... Loaded to different address". Expected: two different handles.
- Fix: In dll_list::alloc() in dll_init.cc, look up DLL_NATIVE by its handle (find (h, true)) instead of find_by_modname(). (Tried.)
- Run: `./run dlfcn/same_name.c`
- Printed:

		BUG: dlopen() of a/plugin.dll and b/plugin.dll: wait status 0, expected 0x2a00

## dlopen() with RTLD_NOLOAD loads the library if it isn't loaded yet

- Line 275, medium, ran on Windows.
- Problem: If GetModuleHandleExW() doesn't find the library, the code for RTLD_NOLOAD goes on to LoadLibraryW(). So the library gets loaded and its constructors run, though `<dlfcn.h>` promises NULL in this case.
- Example: dlopen ("cygz.dll", RTLD_LAZY | RTLD_NOLOAD) in a program that hasn't loaded it returns a handle. Expected: NULL, as on Linux.
- Fix: Call LoadLibraryW() only without RTLD_NOLOAD, i.e. put it into an else branch. Tried out, works. Change this together with line 272.
- Run: `./run dlfcn/noload_loads.c`
- Printed:

		BUG: dlopen ("cygz.dll", RTLD_LAZY | RTLD_NOLOAD) returned 0x3fd9a0000, expected NULL, because nobody has loaded it

## dlclose() fails for a handle from dlopen() with RTLD_NOLOAD, and the library stays loaded

- Line 272, medium, ran on Windows.
- Problem: With RTLD_NOLOAD, GetModuleHandleExW() increases the reference count of Windows, but the break skips the code that increases d->count. So the last dlclose() finds a count of 0 and fails without calling FreeLibrary(). Together with RTLD_NODELETE, d->count isn't set to INT_MIN either, so children don't keep the library.
- Example: h1 = dlopen ("cygz.dll", RTLD_LAZY); h2 = dlopen ("cygz.dll", RTLD_LAZY | RTLD_NOLOAD); dlclose (h1) returns 0, but dlclose (h2) returns -1 and the DLL stays loaded. Expected: 0, and the DLL is unloaded.
- Fix: Remove the break, call GetModuleHandleExW() with flags 0 there, and go through the same reference counting as after LoadLibraryW(). (Tried.)
- Run: `./run dlfcn/noload_count.c`
- Printed:

		BUG: dlclose() of the handle from RTLD_NOLOAD returned -1 (No such file or directory), expected 0

## dlsym() with a handle, also from dlopen(NULL), ignores the libraries that the module depends on

- Line 337, medium, ran on Windows.
- Problem: dlsym() only calls GetProcAddress() for the one module. POSIX and Linux also search its dependencies, and for the handle from dlopen (NULL) all global libraries. So dlsym (dlopen (NULL), ...) finds nothing in the C library.
- Example: dlsym (dlopen (NULL, RTLD_LAZY), "printf") returns NULL. Expected: the address of printf(). dlsym (dlopen ("cygreadline7.dll", RTLD_LAZY), "tputs") returns NULL, too, though the DLL depends on cygncursesw-10.dll, which has it.
- Fix: Treat the handle of the program (GetModuleHandle (NULL)) like RTLD_DEFAULT; Tried part out, and it works. For other handles, also search the DLLs in the import table of the module, as populate_deps() in dll_init.cc finds them.
- Run: `./run dlfcn/dlsym_deps.c`
- Printed:

		BUG: dlsym (dlopen (NULL), "printf") returned 0x0, expected the address of printf()

## dlopen("./NAME") loads a library from another directory if ./NAME doesn't exist

- Line 255, medium, ran on Windows.
- Problem: If the file isn't found, dlopen() turns the name into a relative Windows path, which drops "./", and lets LoadLibraryW() search the directory of the program, the system directories and PATH. That is meant for names without a slash. A name with a slash must only mean that one file.
- Example: In an empty directory, dlopen ("./cygz.dll", RTLD_LAZY) loads /usr/bin/cygz.dll, and dlopen ("./version.dll", RTLD_LAZY) also succeeds. Expected: NULL, as on Linux.
- Fix: If have_dir is true and finder.find() fails, set errno to ENOENT and give up instead of using the fallback. (Tried.)
- Run: `./run dlfcn/slash_search.c`
- Printed:

		BUG: dlopen ("./cygz.dll") in an empty directory returned 0x3fd9a0000 (/usr/bin/cygz.dll), expected NULL

## RTLD_NODELETE of a Windows DLL is forgotten after fork()

- Line 296, low, ran on Windows.
- Problem: When dlopen() makes the record of a DLL that isn't a Cygwin DLL, it ignores RTLD_NODELETE, so the count is 1 and not INT_MIN. The child therefore doesn't pin the DLL again, and its dlclose() unloads it, while function pointers may still point into it. In the parent, a second dlclose() after two calls of dlopen() is fine, but only because the second dlopen() sets INT_MIN.
- Example: dlopen ("/cygdrive/c/Windows/System32/version.dll", RTLD_LAZY | RTLD_NODELETE), fork(), and dlclose() in the child: the DLL is gone. Expected: it stays loaded, as in the parent.
- Fix: After dlls.alloc (..., DLL_NATIVE), set count of the returned record to INT_MIN if nodelete is set. (Tried.)
- Run: `./run dlfcn/nodelete_native.c`
- Printed:

		BUG: in the child, after dlclose() = 0, version.dll is unloaded, expected loaded

## dlopen() of a name longer than about 65,480 characters ends the process

- Line 53, low, ran on Windows.
- Problem: tmp_pathbuf_allocator::alloc() calls api_fatal() if one block needs more than 64 KB, and dlopen() copies the name into such a block without checking its length. So a too long string ends the process instead of giving an error.
- Example: dlopen() with a name of 70000 times 'a': "fatal error - temporary buffer too small for 70049 bytes", and the process ends. Expected: NULL, and dlerror() says "File name too long", as on Linux.
- Fix: At the start of dlopen(), fail with ENAMETOOLONG if strlen (name) >= PATH_MAX. (Tried.)
- Run: `./run dlfcn/long_name.c`
- Printed:

		BUG: dlopen() of a name of 70000 characters: wait status 0x1, expected 0x2a00 (dlopen() returned NULL)

## dlerror() says "No error" or something unrelated after dlopen() or dlsym() failed

- Line 257, low, ran on Windows.
- Problem: dlerror() gets its text from errno, but dlopen() doesn't set errno when path_conv reports an error (a too long name or a loop of symlinks), and dlsym() doesn't if RTLD_DEFAULT finds nothing. So the text describes whatever error came before. For a symbol that is missing in a handle, it is "No such process", because ERROR_PROC_NOT_FOUND becomes ESRCH.
- Example: errno = 0; dlsym (RTLD_DEFAULT, "no_such_symbol"); dlerror() returns "No error". With errno = EAGAIN before a dlopen() of a name of 5000 characters, it returns "Resource temporarily unavailable". Expected: a text about the missing symbol, or "File name too long".
- Fix: Call set_errno (real_filename.error) before the break in dlopen(). For symbols that aren't found, let dlsym() pass its own text, such as "undefined symbol: NAME", to set_dl_error(), which ignores its argument now.
- Run: `./run dlfcn/dlerror_text.c`
- Printed:

		BUG: after dlsym (RTLD_DEFAULT, "no_such_symbol"), dlerror() returned "No error"

## dlopen() and dlclose() in several threads lose a reference count, so dlclose() fails

- Line 286, low, ran on Windows.
- Problem: dlopen() and dlclose() search the list of DLLs and change d->count without dlls.guard() or atomic operations. If two threads change the count of the same DLL at once, one change is lost. Then a later dlclose() fails with ENOENT, and the DLL is never unloaded.
- Example: 12 threads call dlopen ("/usr/bin/cygz.dll", RTLD_LAZY) and dlclose() in a loop: one of about 10000 calls of dlclose() returns -1. Expected: none.
- Fix: Hold dlls.guard (true) around dlls.find() and the change of the count in both functions, but not around LoadLibraryW() and FreeLibrary(). Tried out: 0 of 39940 calls failed.
- Run: `T=60 ./run dlfcn/count_race.c`
- Printed:

		BUG: 1 of 7120 calls of dlclose() failed, expected 0

## In a child of fork() that used /var/run/cygfork, dladdr() returns the path of the hardlink

- Line 413, low, ran on Windows.
- Problem: If fork() had to use the hardlinks in /var/run/cygfork, the child loads its DLLs from there, and GetModuleFileNameW() returns that temporary path. So a program that finds its files relative to its DLL with dladdr() looks in the wrong directory. This only happens if /var/run/cygfork exists and a DLL or the program was replaced or renamed.
- Example: dlopen ("/test/plug/foo.dll"), rename the file, fork(), and dladdr() in the child: dli_fname is /var/run/cygfork/S-1-5-.../foo.dll. Expected: /test/plug/foo.dll, as in the parent.
- Fix: If dlls.find (hModule, true) has a record, convert its ntname with dlls.form_shortname() instead of calling GetModuleFileNameW(). (Tried.)
- Run: `./run -c 'mkdir -m a=rwxt -p /var/run/cygfork'; ./run dlfcn/dladdr_fork.c; ./run -c 'rm -rf /var/run/cygfork'`
- Printed:

		BUG: in the child, dladdr() returned /var/run/cygfork/S-1-5-21-2116567508-2454610580-2694450607-1000/00060000000957A2@00000ADC00005CC0/0008000000095753/foo.dll, expected /test/plug/foo.dll

## dlopen("/libNAME.so") doesn't look for /cygNAME.dll in the root directory

- Line 219, low, ran on Windows.
- Problem: For a file directly in the root directory, dirlen is 0, and pathfinder::add_searchdir() ignores empty directories. So the names with "cyg" and ".dll" are never tried there, only the exact name through the fallback.
- Example: With /cygrootdir.dll present, dlopen ("/librootdir.so", RTLD_LAZY) returns NULL. Expected: a handle, as for /tmp/librootdir.so with /tmp/cygrootdir.dll.
- Fix: If dirlen is 0, call finder.add_searchdir ("/.", 2) instead. (Tried.)
- Run: `./run dlfcn/root_dir.c`
- Printed:

		BUG: dlopen() found /tmp/cygrootdir.dll for /tmp/librootdir.so: 0x3fd9a0000, and /cygrootdir.dll for /librootdir.so: 0x0

## What else was checked

I read all of dlfcn.cc, pathfinder.h, vstrlist.h and dll_init.cc, and ran each reported bug on the unchanged DLL; trial fixes cured all of them except two parts that I didn't implement: dependencies of other handles in dlsym(), and the text for a missing symbol. These suspicions were wrong: dladdr (NULL), RTLD_NODELETE with hardlinks, API sets or names without a suffix, and crashes with about 40 odd names; the search of the current directory and PATH for names without a slash is on purpose, and dlerror() keeping an old error after a later success follows POSIX, though glibc clears it. I also saw that fork() fails or hangs while another thread is in dlopen() or dlclose(), and that it fails if a dlopened Windows DLL without ASLR lands at another address in the child, although the comment at line 293 says that doesn't matter; I left both out because their cause is in dll_init.cc and fork.cc, and the notes of the agent for dll_init.cc already have them. That agent also has a rare crash when threads dlopen() different Windows DLLs at once (dlopen() calls dlls.alloc() without the loader lock), which I couldn't reproduce in about 6000 tries.
