# Bugs found in winsup/cygwin/mm/mmap.cc

[README.md](../README.md) explains this.

## mmap() and calloc() return memory with old data; new shared memory may still belong to a child

- Line 482, high, ran on Windows.
- Problem: munmap() of a part of an anonymous mapping only sets PAGE_NOACCESS, and try_map()/map_pages() later reuse these pages by setting the protection again, without clearing them. calloc() doesn't clear large blocks, because it relies on mmap(), so it returns garbage. Reused pages of a MAP_SHARED mapping are still the same memory as in child processes that kept the old mapping, and MAP_FIXED over an anonymous mapping keeps the old contents, too.
- Example: p = mmap(32 pages, private, anonymous); memset(p, 'x', 32 pages); munmap(p + 16 pages, 16 pages); calloc(1, 8 pages) contains 0x78, expected 0. With MAP_SHARED|MAP_ANONYMOUS, a child's write to the old mapping appears in the parent's new one.
- Fix: For private anonymous mappings, decommit the pages in unmap_pages() and commit them again in map_pages() (with MAP_FIXED, decommit first), and decommit them in the child in fixup_mmaps_after_fork(), too; never reuse pages of shared mappings. Tried in a changed DLL and it works; it also frees the memory, which now stays committed until the whole mapping is gone.
- Run: `./run mm-mmap/recycle.c`
- Printed:

		BUG: calloc() returned memory with 0x78 in it, expected 0 / BUG: the parent's new shared mapping contains "child's", expected "parent's"

## Access to MAP_NORESERVE memory hangs instead of raising SIGSEGV, and mprotect(PROT_READ) is not enforced

- Line 789, high, ran on Windows.
- Problem: After any access violation in a MAP_NORESERVE mapping, mmap_is_attached_or_noreserve() commits the page with the protection of the original mmap() and reports success, and the handler retries the access. If that protection forbids the access, this repeats forever with full CPU load. It also undoes a later mprotect(PROT_READ), makes pages accessible again after munmap(), and hangs when new PROT_READ|PROT_WRITE memory reuses pages of a PROT_NONE mapping.
- Example: p = mmap(NULL, 4 pages, PROT_NONE, MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE); reading `*p` hangs, expected SIGSEGV. After munmap(p + 2 pages, 2 pages), mmap(2 pages, PROT_READ|PROT_WRITE, same flags) returns these pages, and the first write hangs.
- Fix: Return MMAP_NONE if the page isn't set in page_map, if the mapping is PROT_NONE, or if the page is already committed and its protection forbids the access; and reuse pages of a MAP_NORESERVE mapping only if the protection is the same. Tried in a changed DLL: all four cases are right then.
- Run: `T=40 ./run mm-mmap/noreserveprot.c`
- Printed:

		BUG: a read of PROT_NONE memory hangs, expected SIGSEGV / BUG: a write to new PROT_READ|PROT_WRITE memory hangs, expected success / BUG: write after mprotect(PROT_READ) gets signal 0, expected 11

## System calls and fread() fail or crash with MAP_NORESERVE memory that wasn't touched before

- Line 747, medium, ran on Windows.
- Problem: Pages of MAP_NORESERVE are only committed when exception::handle() sees the fault, or in read()/pread() of files. Windows calls and functions with a `__try` block return EFAULT instead (recv() even resets the connection). If a function without `__try` faults, such as fread() or fstat(), Windows often can't find Cygwin's handler, because `_sigfe` replaced the return address on the stack (scripts/gendef), and the process dies, depending on what is on the caller's stack.
- Example: p = mmap(NULL, 1 MB, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE, -1, 0); read(pipe, p, 5) fails with EFAULT, expected 5. recv(socket, p, 5, 0) fails with ECONNABORTED. fread(p, 1, 100, fp) kills the process, expected 100.
- Fix: In dcrt0.cc/exceptions.cc, add a vectored exception handler that commits such pages before anything else sees the fault, and let myfault_altstack_handler() ignore an exception that it has handled (tried: fixes fread(), fstat(), stat(), getcwd() etc.). Before read and write calls of Windows, touch or commit the buffer.
- Run: `./run mm-mmap/noreserveio.c`
- Printed:

		BUG: read() from a pipe = -1 (Bad address), expected 5 / BUG: recv() = -1 (Software caused connection abort), expected 5 / BUG: fread() ended the process with wait status 0xb, expected 0

## fork() fails with EAGAIN while another thread is in munmap() of a large mapping

- Line 1822, medium, ran on Windows.
- Problem: fork() holds the locks of malloc() and the cygheap, but not mmap_lock. So the child can copy a list with a mapping that another thread of the parent is just removing. Then fixup_mmaps_after_fork() finds the memory gone in the parent, the child ends with "recreate_mmaps_after_fork_failed", and fork() fails without a retry.
- Example: One thread maps, fills and unmaps 192 MB in a loop, the main thread calls fork(). About 1 in 4 calls fails with EAGAIN, expected none. With 16 MB and less, it was 1 to 7 % on a busy machine.
- Fix: In frok::parent() (fork.cc), take mmap_lock between `__malloc_lock()` and cygheap->lock(), and release it where these are released. Tried in a changed DLL: 0 of 150 calls failed.
- Run: `T=100 ./run mm-mmap/forkrace.c`
- Printed:

		BUG: 3 of 14 fork() calls failed, expected 0

## After mprotect(PROT_NONE) of a page in malloc()ed memory, a forked child has an incomplete heap

- Line 1339, medium, ran on Windows.
- Problem: The child copies the heap and the program's data with one ReadProcessMemory() each, which stops at the first page without access. child_copy() (fork.cc) then returns false, but child_info_fork::handle_fork() (dcrt0.cc) ignores that, so the child goes on with zeros in the rest of the heap. Protections such as PROT_READ on the heap or on static data are also missing in the child.
- Example: posix_memalign(&stack, 64 KB, 128 KB); mprotect(stack, 64 KB, PROT_NONE) as a guard page; text = malloc(64 KB); strcpy(text, "parent's text"); fork(). In the child, text is "", expected "parent's text".
- Fix: In child_copy(), go through the regions with VirtualQueryEx(), make PAGE_NOACCESS pages readable for the moment of copying, and set the same protection in the child, as fixup_mmaps_after_fork() does. handle_fork() must also end the child if copying fails.
- Run: `./run mm-mmap/forkguard.c`
- Printed:

		BUG: the child's heap has "" and "", expected "parent's text" and "stack"

## mprotect(PROT_NONE) deletes the contents of MAP_NORESERVE memory

- Line 1301, medium, ran on Windows.
- Problem: For MAP_NORESERVE mappings, mprotect() with PROT_NONE calls VirtualFree(MEM_DECOMMIT), which throws the data away. After mprotect(PROT_READ|PROT_WRITE), the memory contains zeros. On Linux, mprotect() never changes the contents.
- Example: p = mmap(4 pages, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE); strcpy(p, "data"); mprotect(p, page, PROT_NONE); mprotect(p, page, PROT_READ|PROT_WRITE); p contains "", expected "data".
- Fix: Don't decommit: call VirtualAlloc(MEM_COMMIT, PAGE_NOACCESS), as for the other protections, which keeps the contents (tried), or only change the protection of the pages that are committed.
- Run: `./run mm-mmap/noreservenone.c`
- Printed:

		BUG: after mprotect(PROT_NONE) and mprotect(PROT_READ|PROT_WRITE), the memory contains "", expected "data"

## posix_madvise(POSIX_MADV_DONTNEED) deletes data, and so does madvise() on shared memory

- Line 1480, medium, ran on Windows.
- Problem: DiscardVirtualMemory() throws the contents away. POSIX says that posix_madvise() has no effect on the contents, so glibc does nothing for this advice. With madvise(MADV_DONTNEED), Linux keeps the contents of shared mappings, and fails with EINVAL if the address isn't aligned, while Cygwin rounds it down and also deletes the data before the address.
- Example: p = mmap(private, anonymous); strcpy(p, "data"); posix_madvise(p, page, POSIX_MADV_DONTNEED) = 0; p contains "", expected "data". The same with madvise(MADV_DONTNEED) on a MAP_SHARED|MAP_ANONYMOUS mapping.
- Fix: Let posix_madvise(POSIX_MADV_DONTNEED) only check its arguments. In madvise(), fail with EINVAL for an unaligned address, and skip DiscardVirtualMemory() for memory that isn't MEM_PRIVATE.
- Run: `./run mm-mmap/dontneed.c`
- Printed:

		BUG: after posix_madvise() = 0, the memory contains "", expected "data" / BUG: after madvise() = 0, the shared memory contains "", expected "data"

## A new anonymous mapping can be a part of a file, so writes to it change the file

- Line 703, medium, ran on Windows.
- Problem: mmap_list::set() doesn't initialize hash for the list of anonymous mappings, and get_list_by_fd() compares it even for that list. If the memory of the list was used for the list of a file before, it still has that file's inode number, so new mappings of the file are added to the anonymous list. If such a mapping is partly unmapped, the next anonymous mmap() (or a large malloc()) gets its pages.
- Example: The first mapping of the process is one of a file: mmap(file), munmap(), mmap(anonymous), mmap(the same file, 4 pages, MAP_SHARED), munmap(2 pages of it), mmap(2 pages, MAP_SHARED|MAP_ANONYMOUS). The new memory contains data of the file, and what is written to it ends up in the file.
- Fix: In get_list_by_fd(), compare the hash only if !ml->anonymous() (tried, works), or set hash to 0 in mmap_list::set().
- Run: `./run mm-mmap/anonlist.c`
- Printed:

		BUG: new anonymous memory contains 0x66, expected 0 / BUG: after a write to that memory, the file contains "secret", expected "ffffff"

## A program started with exec() keeps the mapped files of its parent open, so they can't be truncated

- Line 139, medium, ran on Windows.
- Problem: The section handles are created with OBJ_INHERIT so that fork() works. But a program that is started later inherits them, too, and never closes them. As long as it runs, Windows refuses to truncate the file, although nobody maps it anymore.
- Example: p = mmap(file, MAP_SHARED); fork() and exec("sleep 5") in the child; munmap(p); ftruncate(fd, 0) fails with EACCES until sleep ends, expected 0.
- Fix: Create the section without OBJ_INHERIT, and let fixup_mmaps_after_fork() get each handle from the parent with DuplicateHandle(); its process handle already has the right for that. (Tried.)
- Run: `./run mm-mmap/execsection.c`
- Printed:

		BUG: after munmap(), ftruncate() = -1 (Permission denied), expected 0

## msync(MS_SYNC) doesn't flush the file to disk: FlushFileBuffers() gets the wrong handle

- Line 1784, medium, ran on Windows.
- Problem: fhandler_disk_file::msync() passes the handle of the section to FlushFileBuffers(), which needs the handle of a file. It always fails with ERROR_INVALID_HANDLE, and msync() ignores that and returns 0. So neither the metadata nor the cache of the disk gets flushed, and data can be lost in a power failure, although MS_SYNC promises otherwise.
- Example: p = mmap(file, MAP_SHARED); p[0] = 'x'; msync(p, len, MS_SYNC) returns 0, but its FlushFileBuffers() fails with error 6. In fsync(), it succeeds.
- Fix: Keep a duplicate of the file's handle in mmap_record, pass that to FlushFileBuffers(), and report its failure.
- Run: `./run mm-mmap/msyncflush.c`
- Printed:

		BUG: msync() = 0: FlushFileBuffers() was called 1 times, returned 0, error 6, expected 1 and no error

## msync() fails if the mapping is longer than the file, or if the range has two mappings

- Line 1234, medium, ran on Windows.
- Problem: The whole range must lie in one mmap_record. But the pages beyond the end of a file are a record of their own, so msync() of the length that was given to mmap() fails with ENOMEM. If the length is only rounded up to a page, FlushViewOfFile() gets more than the view has, and msync() fails with EINVAL.
- Example: p = mmap(NULL, 65536, PROT_READ|PROT_WRITE, MAP_SHARED, fd of a file of 100 bytes, 0); msync(p, 65536, MS_SYNC) = -1 EINVAL, expected 0. With 3 pages, it is ENOMEM.
- Fix: Go through all records that match() the range, as munmap() does, flush the intersection with each, and fail with ENOMEM only if a page belongs to none of them.
- Run: `./run mm-mmap/msyncrange.c`
- Printed:

		BUG: msync() of one page for a file of 100 bytes = -1 (Invalid argument), expected 0 / BUG: msync() of 3 pages for a file of 100 bytes = -1 (Cannot allocate memory), expected 0

## mlock() fails with EFAULT for local variables and mappings of small files

- Line 1357, medium, ran on Windows.
- Problem: mlock() extends the range to blocks of 64 KB. Windows can only lock committed pages, so it fails if any page of these blocks isn't committed, such as below the used part of the stack, or behind the last 4 KB page of a file. Windows itself locks single 4 KB pages.
- Example: char password[100]; mlock(password, 100) = -1 EFAULT, expected 0. VirtualLock() of the same variable works.
- Fix: Use wincap.page_size() instead of wincap.allocation_granularity() in mlock() and munlock(). (Tried.)
- Run: `./run mm-mmap/mlock.c`
- Printed:

		BUG: mlock() of a local variable = -1 (Bad address), expected 0 / BUG: mlock() of the mapping of a small file = -1 (Bad address), expected 0

## munlock() fails with EACCES if a page of the range isn't locked

- Line 1421, low, ran on Windows.
- Problem: NtUnlockVirtualMemory() fails with STATUS_NOT_LOCKED if any page of the range isn't locked, and munlock() reports that as EACCES. On Linux, unlocking such a page succeeds.
- Example: Two secrets are in the same page: mlock(p, 32); mlock(p + 32, 32); munlock(p, 32) = 0; munlock(p + 32, 32) = -1 EACCES, expected 0.
- Fix: On STATUS_NOT_LOCKED, unlock the range page by page, ignore that status for each page, and return 0.
- Run: `./run mm-mmap/munlock.c`
- Printed:

		BUG: munlock() = 0, second munlock() = -1 (Permission denied), expected 0 and 0

## mprotect() of pages beyond the end of a file returns -1 without setting errno

- Line 1295, low, ran on Windows.
- Problem: For the pages that stand for the part beyond the end of a file, the loop continues without setting ret, which is still false. If the range contains only such pages, mprotect() returns -1, and errno keeps its old value.
- Example: p = mmap(NULL, page, PROT_READ|PROT_WRITE, MAP_SHARED, fd of an empty file, 0); mprotect(p, page, PROT_READ) = -1 with errno 0, expected 0.
- Fix: Set ret = true before the continue for attached records.
- Run: `./run mm-mmap/mprotecterr.c`
- Printed:

		BUG: mprotect() of a page beyond the end of a file = -1, errno 0, expected 0

## mprotect() returns 0 although it failed for one of several mappings

- Line 1310, low, ran on Windows.
- Problem: After a failure, break only leaves the inner loop. The outer loop goes on with the next list of mappings, and if that succeeds, ret becomes true again. So the program believes that the whole range has the new protection.
- Example: A page of a read-only file (MAP_SHARED) is followed by an anonymous page that was mapped earlier. mprotect() of both with PROT_READ|PROT_WRITE = 0, expected -1. A write to the file's page then raises SIGSEGV.
- Fix: Leave both loops after a failure.
- Run: `./run mm-mmap/mprotecterr.c`
- Printed:

		BUG: mprotect() of a read-only file and anonymous memory = 0, then writing to the file's page gets signal 11, expected -1

## mprotect() succeeds for pages that munmap() has removed, and makes them accessible again

- Line 1292, low, ran on Windows.
- Problem: match() only compares addresses and ignores page_map, which knows the pages that were unmapped. So mprotect() works on them as if they were still mapped. Linux fails with ENOMEM.
- Example: p = mmap(2 pages, anonymous); munmap(p + page, page); mprotect(p + page, page, PROT_READ|PROT_WRITE) = 0, and writing there works, expected -1 ENOMEM and SIGSEGV.
- Fix: Before changing a record's pages, check them in page_map, and fail with ENOMEM if one isn't set.
- Run: `./run mm-mmap/mprotecterr.c`
- Printed:

		BUG: mprotect() after munmap() = 0, then writing gets signal 0, expected -1 and 11

## mprotect() of 0 bytes fails with EINVAL

- Line 1339, low, ran on Windows.
- Problem: With a length of 0, no record matches, so mprotect() calls VirtualProtect() with a size of 0, which fails. On Linux, this does nothing and returns 0.
- Example: mprotect(p, 0, PROT_READ) = -1 EINVAL, expected 0.
- Fix: Return 0 if len is 0, after checking the alignment of the address.
- Run: `./run mm-mmap/mprotecterr.c`
- Printed:

		BUG: mprotect() of 0 bytes = -1 (Invalid argument), expected 0

## mmap() fails with EAGAIN or EINVAL instead of ENOMEM when there is not enough memory

- Line 1641, low, ran on Windows.
- Problem: fhandler_dev_zero::mmap() translates the error of VirtualAlloc2() with the usual table. ERROR_COMMITMENT_LIMIT becomes EAGAIN there, and a size beyond the address space gives EINVAL. POSIX and Linux use ENOMEM for both, and programs check for that to try a smaller size.
- Example: mmap(NULL, 1UL << 46, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0) fails with EAGAIN, and with 1UL << 62 with EINVAL, expected ENOMEM for both.
- Fix: Without MAP_FIXED, set ENOMEM whenever the anonymous allocation fails; mmap() has checked the other arguments before.
- Run: `./run mm-mmap/mmaperr.c`
- Printed:

		BUG: mmap() of 64 TB: Resource temporarily unavailable, expected Cannot allocate memory / BUG: mmap() of 2^62 bytes: Invalid argument, expected Cannot allocate memory

## mmap() with descriptor -1 succeeds without MAP_ANONYMOUS instead of failing with EBADF

- Line 927, low, ran on Windows.
- Problem: mmap() treats a descriptor of -1 like MAP_ANONYMOUS. So a program that passes the result of a failed open() gets a mapping full of zeros instead of an error.
- Example: mmap(NULL, page, PROT_READ, MAP_PRIVATE, -1, 0) succeeds, expected MAP_FAILED with EBADF.
- Fix: Remove the two special cases for fd == -1, so that the check for a valid descriptor sets EBADF.
- Run: `./run mm-mmap/mmaperr.c`
- Printed:

		BUG: mmap() of descriptor -1 without MAP_ANONYMOUS: success, expected Bad file descriptor

## mmap() of a directory succeeds instead of failing with ENODEV

- Line 1002, low, ran on Windows.
- Problem: Directories are FH_FS, too, and have a size of 0. So mmap() treats them like an empty file and returns a mapping that raises SIGBUS at each access.
- Example: mmap(NULL, page, PROT_READ, MAP_PRIVATE, open(".", O_RDONLY), 0) succeeds, expected MAP_FAILED with ENODEV.
- Fix: After fstat_fs(), fail with ENODEV if the file is not a regular file.
- Run: `./run mm-mmap/mmaperr.c`
- Printed:

		BUG: mmap() of a directory: success, expected No such device

## madvise(MADV_DONTNEED) fails with EINVAL for read-only or small file mappings and partly used MAP_NORESERVE memory

- Line 1501, low, ran on Windows.
- Problem: The code wants to ignore that DiscardVirtualMemory() can't handle mappings of files, but it only recognizes pages that are still copy-on-write. Read-only pages, and mappings that end before the next 64 KB boundary, still give EINVAL. MAP_NORESERVE memory fails as a whole if some pages were never used, so an allocator can't give it back. posix_madvise() returns the same error.
- Example: p = mmap(NULL, 256 KB, PROT_READ, MAP_PRIVATE, fd, 0); madvise(p, 256 KB, MADV_DONTNEED) = -1 EINVAL, expected 0.
- Fix: Go through the regions with VirtualQuery(), and call DiscardVirtualMemory() only for those that are MEM_PRIVATE and committed.
- Run: `./run mm-mmap/dontneederr.c`
- Printed:

		BUG: madvise() of a private read-only mapping of a file = -1 (Invalid argument), expected 0 / BUG: madvise() of partly used MAP_NORESERVE memory = -1 (Invalid argument), expected 0

## New MAP_NORESERVE memory can raise SIGBUS, because it reuses pages beyond the end of a file

- Line 650, low, ran on Windows.
- Problem: try_map() doesn't check whether a record or the request stands for pages beyond the end of a file (`__PROT_ATTACH`). Such records have the same flags as MAP_NORESERVE memory. If one was partly unmapped, new anonymous memory can get its pages, and raises SIGBUS.
- Example: p = mmap(4 pages of a file, offset beyond its end); munmap(p + 2 pages, 2 pages); q = mmap(2 pages, MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE); `*q` = 1 raises SIGBUS, expected success.
- Fix: Skip records in try_map() if rec->attached() or attached(new_prot). (Tried.)
- Run: `./run mm-mmap/attached.c`
- Printed:

		BUG: write to new anonymous memory gets signal 10, expected none

## mmap() with MAP_AUTOGROW fails for the last part of a file that is open for reading

- Line 1044, low, ran on Windows.
- Problem: MAP_AUTOGROW should be dropped if the range lies inside the file. The check compares off + len with fsiz, but off was already subtracted from fsiz in line 1017. So the flag stays, and CreateMapping() asks for a writable section, which fails with EACCES for a read-only descriptor.
- Example: A file of 4 pages is opened with O_RDONLY. mmap(NULL, 2 pages, PROT_READ, MAP_SHARED|MAP_AUTOGROW, fd, 2 pages) fails with EACCES, while it works with offset 0.
- Fix: Compare (off_t) len <= fsiz in line 1044.
- Run: `./run mm-mmap/autogrow.c`
- Printed:

		BUG: mmap() of the first half of the file works, of the second half fails, expected success for both

## What else was checked

I read all of mmap.cc, its callers (the exception handler, fork, and what reads into MAP_NORESERVE memory) and the fork's own changes, which look right. All 23 bugs were shown on Windows with the unchanged DLL, and each test program that compiles on Linux passes there (not msyncflush.c and autogrow.c); I also tried fixes for 10 of them in a changed DLL (tentative-fixes.diff in the work directory). Wrong suspicions: the check for "conftest.txt" crashes with pipes or sockets, and protections or written private pages of mappings get lost in fork(). I left out documented or deliberate limits (MAP_FIXED only within one compatible mapping, no memory between the end of a file and the next 64 KB boundary), and that large PROT_NONE mappings without MAP_NORESERVE count against the memory limit, unlike on Linux; the crash of fread() also shows that SIGSEGV handlers aren't always called for faults inside cygwin1.dll, whose cause is in scripts/gendef.
