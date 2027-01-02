# Memory and DLLs

[Known bugs in winsup](../Known%20bugs%20in%20winsup.md) explains this list.

## winsup/cygwin/mm/mmap.cc

[Programs and details](../../prime/bugs/mm-mmap/bugs.md)

- 482 (high): mmap() and calloc() return memory with old data; new shared memory may still belong to a child. Fix: For private anonymous mappings, decommit the pages in unmap_pages() and commit them again in map_pages() (with MAP_FIXED, decommit first), and decommit them in the child in fixup_mmaps_after_fork(), too; never reuse pages of shared mappings. Tried in a changed DLL and it works; it also frees the memory, which now stays committed until the whole mapping is gone. [recycle.c]
- 789 (high): Access to MAP_NORESERVE memory hangs instead of raising SIGSEGV, and mprotect(PROT_READ) is not enforced. Fix: Return MMAP_NONE if the page isn't set in page_map, if the mapping is PROT_NONE, or if the page is already committed and its protection forbids the access; and reuse pages of a MAP_NORESERVE mapping only if the protection is the same. Tried in a changed DLL: all four cases are right then. [noreserveprot.c]
- 747 (medium): System calls and fread() fail or crash with MAP_NORESERVE memory that wasn't touched before. Fix: In dcrt0.cc/exceptions.cc, add a vectored exception handler that commits such pages before anything else sees the fault, and let myfault_altstack_handler() ignore an exception that it has handled (tried: fixes fread(), fstat(), stat(), getcwd() etc.). Before read and write calls of Windows, touch or commit the buffer. [noreserveio.c]
- 1822 (medium): fork() fails with EAGAIN while another thread is in munmap() of a large mapping. Fix: In frok::parent() (fork.cc), take mmap_lock between `__malloc_lock()` and cygheap->lock(), and release it where these are released. Tried in a changed DLL: 0 of 150 calls failed. [forkrace.c]
- 1339 (medium): After mprotect(PROT_NONE) of a page in malloc()ed memory, a forked child has an incomplete heap. Fix: In child_copy(), go through the regions with VirtualQueryEx(), make PAGE_NOACCESS pages readable for the moment of copying, and set the same protection in the child, as fixup_mmaps_after_fork() does. handle_fork() must also end the child if copying fails. [forkguard.c]
- 1301 (medium): mprotect(PROT_NONE) deletes the contents of MAP_NORESERVE memory. Fix: Don't decommit: call VirtualAlloc(MEM_COMMIT, PAGE_NOACCESS), as for the other protections, which keeps the contents (tried), or only change the protection of the pages that are committed. [noreservenone.c]
- 1480 (medium): posix_madvise(POSIX_MADV_DONTNEED) deletes data, and so does madvise() on shared memory. Fix: Let posix_madvise(POSIX_MADV_DONTNEED) only check its arguments. In madvise(), fail with EINVAL for an unaligned address, and skip DiscardVirtualMemory() for memory that isn't MEM_PRIVATE. [dontneed.c]
- 703 (medium): A new anonymous mapping can be a part of a file, so writes to it change the file. Fix: In get_list_by_fd(), compare the hash only if !ml->anonymous() (tried, works), or set hash to 0 in mmap_list::set(). [anonlist.c]
- 139 (medium): A program started with exec() keeps the mapped files of its parent open, so they can't be truncated. Fix: Create the section without OBJ_INHERIT, and let fixup_mmaps_after_fork() get each handle from the parent with DuplicateHandle(); its process handle already has the right for that. (Tried.) [execsection.c]
- 1784 (medium): msync(MS_SYNC) doesn't flush the file to disk: FlushFileBuffers() gets the wrong handle. Fix: Keep a duplicate of the file's handle in mmap_record, pass that to FlushFileBuffers(), and report its failure. [msyncflush.c]
- 1234 (medium): msync() fails if the mapping is longer than the file, or if the range has two mappings. Fix: Go through all records that match() the range, as munmap() does, flush the intersection with each, and fail with ENOMEM only if a page belongs to none of them. [msyncrange.c]
- 1357 (medium): mlock() fails with EFAULT for local variables and mappings of small files. Fix: Use wincap.page_size() instead of wincap.allocation_granularity() in mlock() and munlock(). (Tried.) [mlock.c]
- 1421 (low): munlock() fails with EACCES if a page of the range isn't locked. Fix: On STATUS_NOT_LOCKED, unlock the range page by page, ignore that status for each page, and return 0. [munlock.c]
- 1295 (low): mprotect() of pages beyond the end of a file returns -1 without setting errno. Fix: Set ret = true before the continue for attached records. [mprotecterr.c]
- 1310 (low): mprotect() returns 0 although it failed for one of several mappings. Fix: Leave both loops after a failure. [mprotecterr.c]
- 1292 (low): mprotect() succeeds for pages that munmap() has removed, and makes them accessible again. Fix: Before changing a record's pages, check them in page_map, and fail with ENOMEM if one isn't set. [mprotecterr.c]
- 1339 (low): mprotect() of 0 bytes fails with EINVAL. Fix: Return 0 if len is 0, after checking the alignment of the address. [mprotecterr.c]
- 1641 (low): mmap() fails with EAGAIN or EINVAL instead of ENOMEM when there is not enough memory. Fix: Without MAP_FIXED, set ENOMEM whenever the anonymous allocation fails; mmap() has checked the other arguments before. [mmaperr.c]
- 927 (low): mmap() with descriptor -1 succeeds without MAP_ANONYMOUS instead of failing with EBADF. Fix: Remove the two special cases for fd == -1, so that the check for a valid descriptor sets EBADF. [mmaperr.c]
- 1002 (low): mmap() of a directory succeeds instead of failing with ENODEV. Fix: After fstat_fs(), fail with ENODEV if the file is not a regular file. [mmaperr.c]
- 1501 (low): madvise(MADV_DONTNEED) fails with EINVAL for read-only or small file mappings and partly used MAP_NORESERVE memory. Fix: Go through the regions with VirtualQuery(), and call DiscardVirtualMemory() only for those that are MEM_PRIVATE and committed. [dontneederr.c]
- 650 (low): New MAP_NORESERVE memory can raise SIGBUS, because it reuses pages beyond the end of a file. Fix: Skip records in try_map() if rec->attached() or attached(new_prot). (Tried.) [attached.c]
- 1044 (low): mmap() with MAP_AUTOGROW fails for the last part of a file that is open for reading. Fix: Compare (off_t) len <= fsiz in line 1044. [autogrow.c]

## winsup/cygwin/dll_init.cc

[Programs and details](../../prime/bugs/dll_init/bugs.md)

- 863 (high): fork() loads LD_PRELOAD into the child as a linked DLL; nested forks then fail. Fix: Remove the call of ld_preload() from frok::child() in fork.cc: load_after_fork() already reloads whatever was really preloaded. The program prints ok with a DLL changed this way. [preload.c]
- 313 (high): fork() while another thread is in dlopen() or dlclose() fails or hangs. Fix: In dofork() (fork.cc), hold dlls.guard() in the parent from before topsort() until grouped.parent() has returned; make dll_list::protect NO_COPY; and in alloc() take the guard before filling the buffer. With these changes, 0 of 9000 fork()s failed or hung. [race.c]
- 579 (high): fork() crashes the process after dlclose() of a Windows DLL. Fix: Call find (retaddr, true) in detach(). The program prints ok with this change. Also reported for dlfcn.cc:367. [native_dlclose.c]
- 122 (medium): fork() always fails in programs whose path is longer than 260 characters. Fix: In form_shortname(), keep the name as `\\?\`... if it has MAX_PATH characters or more, or if neither X: nor UNC\ follows the prefix. The program prints ok with this change. [longpath.c]
- 279 (medium): fork() fails if a program loads a DLL with the file name of a linked one. Fix: When alloc() calls find_by_modname() for DLL_LINK or DLL_SELF, only accept entries of the same type. The program prints ok with this change. [linked_samename.cc]
- 747 (medium): fork() always fails if two relocated DLLs need a retry in load_after_fork_impl(). Fix: Skip VirtualFree() only for the DLL that is being retried: remember dll `*retried` = retries ? d : NULL before the loop, and test d != retried instead of !retries. With this, fork() works even with 14 relocated copies. [two_relocated.c]
- 306 (low): dlopen() of Windows DLLs in several threads can end the process. Fix: In alloc(), use a buffer of its own (tmp_pathbuf) for DLL_NATIVE, look for the entry by its handle while holding the guard, and increment its count if it is there. With the separate buffer and the search by handle, an earlier version of the program had no failures in 40 runs. [native_threads.c]
- 811 (low): fork() fails if Windows had to relocate a native DLL without ASLR. Fix: Keep these DLLs in the order in which they were loaded, and use the same reservation and retries as for DLL_LOAD; or at least don't abort for DLL_NATIVE if the address differs. I didn't try either. [native_relocated.c]
- 208 (low): dlopen() and dlclose() misbehave in child handlers of pthread_atfork(). Fix: In dofork() (fork.cc), set `__in_forkee` = FORKED before calling pthread::atforkchild(). The program prints ok with this change. [atfork.c]
- 579 (low): fork() crashes after dlclose() if DllMain() returned FALSE for DLL_PROCESS_DETACH. Fix: In include/cygwin/cygwin_dll.h, call cygwin_detach_dll() for DLL_PROCESS_DETACH whatever Entry() returns. DLLs must be linked again to get the fix. [detach0.c]
- 807 (low): In a forked child, dlclose() doesn't unload the DLLs that a DLL depends on. Fix: After all DLLs are loaded, call FreeLibrary() once for each DLL_LOAD entry with count 0 that another loaded DLL imports. DLLs from LD_PRELOAD or a direct LoadLibrary() also have count 0, but must keep their reference. Not tried. [child_dep.c]
- Listed elsewhere: 321 (dlfcn.cc:296, same_name.c).

## winsup/cygwin/dlfcn.cc

[Programs and details](../../prime/bugs/dlfcn/bugs.md)

- 331 (high): dlsym(RTLD_DEFAULT) returns functions of ntdll.dll and KERNELBASE.dll instead of those of cygwin1.dll. Fix: Go through the modules twice: first only those that dlls.find (module, true) knows (the program, cygwin1.dll and other Cygwin DLLs), then all of them. (Tried.) [default_ntdll.c]
- 296 (high): dlopen() of a second Windows DLL with the same file name kills the process. Fix: In dll_list::alloc() in dll_init.cc, look up DLL_NATIVE by its handle (find (h, true)) instead of find_by_modname(). (Tried.) Also reported for dll_init.cc:321. [same_name.c]
- 275 (medium): dlopen() with RTLD_NOLOAD loads the library if it isn't loaded yet. Fix: Call LoadLibraryW() only without RTLD_NOLOAD, i.e. put it into an else branch. Tried out, works. Change this together with line 272. [noload_loads.c]
- 272 (medium): dlclose() fails for a handle from dlopen() with RTLD_NOLOAD, and the library stays loaded. Fix: Remove the break, call GetModuleHandleExW() with flags 0 there, and go through the same reference counting as after LoadLibraryW(). (Tried.) [noload_count.c]
- 337 (medium): dlsym() with a handle, also from dlopen(NULL), ignores the libraries that the module depends on. Fix: Treat the handle of the program (GetModuleHandle (NULL)) like RTLD_DEFAULT; Tried part out, and it works. For other handles, also search the DLLs in the import table of the module, as populate_deps() in dll_init.cc finds them. [dlsym_deps.c]
- 255 (medium): dlopen("./NAME") loads a library from another directory if ./NAME doesn't exist. Fix: If have_dir is true and finder.find() fails, set errno to ENOENT and give up instead of using the fallback. (Tried.) [slash_search.c]
- 296 (low): RTLD_NODELETE of a Windows DLL is forgotten after fork(). Fix: After dlls.alloc (..., DLL_NATIVE), set count of the returned record to INT_MIN if nodelete is set. (Tried.) [nodelete_native.c]
- 53 (low): dlopen() of a name longer than about 65,480 characters ends the process. Fix: At the start of dlopen(), fail with ENAMETOOLONG if strlen (name) >= PATH_MAX. (Tried.) [long_name.c]
- 257 (low): dlerror() says "No error" or something unrelated after dlopen() or dlsym() failed. Fix: Call set_errno (real_filename.error) before the break in dlopen(). For symbols that aren't found, let dlsym() pass its own text, such as "undefined symbol: NAME", to set_dl_error(), which ignores its argument now. [dlerror_text.c]
- 286 (low): dlopen() and dlclose() in several threads lose a reference count, so dlclose() fails. Fix: Hold dlls.guard (true) around dlls.find() and the change of the count in both functions, but not around LoadLibraryW() and FreeLibrary(). Tried out: 0 of 39940 calls failed. [count_race.c]
- 413 (low): In a child of fork() that used /var/run/cygfork, dladdr() returns the path of the hardlink. Fix: If dlls.find (hModule, true) has a record, convert its ntname with dlls.form_shortname() instead of calling GetModuleFileNameW(). (Tried.) [dladdr_fork.c]
- 219 (low): dlopen("/libNAME.so") doesn't look for /cygNAME.dll in the root directory. Fix: If dirlen is 0, call finder.add_searchdir ("/.", 2) instead. (Tried.) [root_dir.c]
- Listed elsewhere: 367 (dll_init.cc:579, native_dlclose.c).
