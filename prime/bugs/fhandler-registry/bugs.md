# Bugs found in winsup/cygwin/fhandler/registry.cc

[README.md](../README.md) explains this.

## readdir() leaves out registry values 2048 to 4095 of a key

- Line 29, high, ran on Windows.
- Problem: readdir() packs three things into the 32-bit `__d_position`: 16 bits of position, the value index from bit 16 on, and the flag "enumerating values" in bit 27 (0x8000000). After 2048 values the index overflows into the flag, so the next call goes back to subkeys, sets the flag again, and continues with value 4096. In the same way, more than 65533 subkeys overflow into the value index, so the first values are skipped, and telldir() wraps around.
- Example: `ls` or readdir() of a key with 5000 values returns 2952 of them (expected 5000), without an error; value 2047 also gets d_type DT_DIR. With 65540 subkeys and 5 values, only 4 values are listed.
- Fix: Make `__d_position` a plain counter, and keep the number of subkeys (or the value index and the flag) in the object behind `__d_internal`, next to the hash table. telldir() then returns the whole position.
- Run: `T=100 ./run fhandler-registry/manyvalues.c`
- Printed:

		BUG: readdir() returned 2952 values of 5000, the first missing one is number 2048; 1 of them have DT_DIR

## After fork(), a descriptor of HKEY_CURRENT_USER has a foreign handle in the child; close() closes other files

- Line 819, medium, ran on Windows.
- Problem: For a root key, open() jumps to `success` without calling set_close_on_exec(), so the handle from fetch_hkey() is not inheritable, although the descriptor has no FD_CLOEXEC. After fork(), the same number in the child means nothing, or another object, such as an event of the DLL or a pipe. dup() then fails or duplicates that object, and close() closes it. It affects HKEY_CURRENT_USER, HKEY_CLASSES_ROOT and HKEY_CURRENT_CONFIG.
- Example: fd = open("/proc/registry/HKEY_CURRENT_USER", O_RDONLY); fork(); the child opens pipes, then calls close(fd). In 30 children, dup(fd) failed with EBADF in 22, close(fd) broke a pipe in 10, and 5 hung or crashed. Expected: none, as with HKEY_CURRENT_USER/Software.
- Fix: In the branch for root keys, call set_close_on_exec (!!(flags & O_CLOEXEC)) after set_handle() if the handle is a real one, as the branch for other keys does.
- Run: `T=200 ./run fhandler-registry/forkroot.c`
- Printed:

		BUG: /proc/registry/HKEY_CURRENT_USER: in 30 children, dup() failed in 22, close() failed in 0, it closed a pipe instead in 10, and 5 crashed or hung; expected 0

## dup() of a value directly below HKEY_LOCAL_MACHINE or HKEY_PERFORMANCE_DATA fails and frees its buffer

- Line 874, medium, ran on Windows.
- Problem: The handle of such a file is the predefined key itself, which DuplicateHandle() can't duplicate, but open() only calls nohandle(true) for the root directories. So dup() fails with EBADF. dup_worker() then deletes the half-made copy, whose destructor frees the `filebuf` that the original still uses, and the original's close() frees it again.
- Example: `cat < /proc/registry/HKEY_LOCAL_MACHINE/ServiceLastKnownStatus` (exists on Windows 11) in bash says "0: Bad file descriptor"; without `<` it works. In C, dup() returns -1, and read() of the original then returns the data of the file that was opened next.
- Fix: After set_handle (handle) in open(), call nohandle (true) if handle >= HKEY_CLASSES_ROOT. Also let fhandler_virtual::dup() set the child's `filebuf` to NULL if fhandler_base::dup() fails.
- Run: `./run fhandler-registry/perfdup.c`
- Printed:

		BUG: dup() returned -1 (Bad file descriptor); then the first 8 bytes of the original are "OOOOOOOO", expected "P\0E\0R\0F\0"

## open() of a registry value larger than 1.5 MB aborts the program

- Line 953, medium, ran on Windows.
- Problem: fill_filebuf() gets its buffers with cmalloc_abort() and crealloc_abort(), but the largest block of the cygheap has 1572864 bytes. For anything larger the DLL ends the process with a fatal error. HKEY_PERFORMANCE_DATA/Costly has 1.3 MB even on the idle test VM, and more than the limit once Windows runs 2000 more threads.
- Example: Reading a REG_BINARY value of 1600000 bytes, or HKEY_PERFORMANCE_DATA/Costly with some thousand threads in the system (perfbig.c 3000): "fatal error - cmalloc would have returned NULL". Expected: the data, or an error from open().
- Fix: Use cmalloc() and crealloc(), and let open() fail with ENOMEM or EFBIG if they return NULL. To support such values, the buffer would have to come from elsewhere than the cygheap.
- Run: `./run fhandler-registry/bigvalue.c`
- Printed:

		BUG: reading a value of 1600000 bytes: the program ended with status 0x1 (signal), expected 0

## After fork(), readdir() in the child fails, and closedir() can close another file

- Line 615, medium, ran on Windows.
- Problem: readdir() opens a key of its own for the DIR, whose handle is not inheritable, and nothing opens it again after fork(). So the child's DIR has a handle that is invalid or belongs to another object. readdir() fails with EBADF, and closedir() passes the handle to RegCloseKey(), which closes whatever it is.
- Example: opendir() of a key with 20 subkeys, 5 x readdir(), fork(); in the child, readdir() returns NULL with EBADF at once (expected 17 more entries). If the child opens pipes first, its closedir() broke one of them in 10 of 30 children. POSIX allows either process to go on reading.
- Fix: Make the handle inheritable after open_key() in readdir(), with SetHandleInformation (..., HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT).
- Run: `T=200 ./run fhandler-registry/forkdir.c`
- Printed:

		BUG: readdir() in the child returned 0 more entries (Bad file descriptor), expected 17

## Each open() and lseek() of a registry value leaks memory of the value's size

- Line 953, medium, ran on Windows.
- Problem: fill_filebuf() never frees `tmpbuf`, which has the size of the value. lseek() calls it again, and then it also overwrites `filebuf` without freeing the old one. The memory belongs to the cygheap, is never reused, and is copied to each child process.
- Example: 1000 x open() and close() of a value of 60000 bytes grow the process by 62 MB, and 1000 x lseek(fd, 0, SEEK_SET) by 128 MB. Expected: about 0.
- Fix: Call cfree (tmpbuf) on all ways out, and cfree() an existing `filebuf` before assigning a new one. malloc() and free() would do for tmpbuf, as in fstat().
- Run: `T=90 CC_ARGS=-lpsapi ./run fhandler-registry/leak.c`
- Printed:

		BUG: memory grew by 62652 kB with 1000 x open() and close() of a value of 60000 bytes, by 128316 kB with 1000 x lseek(), expected about 0

## close() of a descriptor of /proc/registry itself fails with EACCES

- Line 907, medium, ran on Windows.
- Problem: The root directory has no handle, so get_handle() is NULL. close() only leaves out INVALID_HANDLE_VALUE and the predefined keys, so it calls RegCloseKey (NULL), which fails. The descriptor is closed, but close() returns -1.
- Example: close(open("/proc/registry", O_RDONLY)) returns -1 with EACCES, expected 0. In Python, os.close() and os.fwalk("/proc/registry") raise PermissionError.
- Fix: In close(), only call RegCloseKey() if the handle is not NULL.
- Run: `./run fhandler-registry/closeroot.c`
- Printed:

		BUG: close() returned -1 (Permission denied), expected 0

## readdir() returns garbage names for values whose names have 256 characters or more

- Line 659, medium, ran on Windows.
- Problem: The names of values can have up to 16383 characters. For a longer one than the buffer, RegEnumValueW() returns ERROR_MORE_DATA and leaves the buffer alone, but readdir() treats that as "buf contains valid data". So it returns whatever was on the stack as a name, or "@", the name of the default value.
- Example: A key whose only value has a name of 256 characters: readdir() returns 78 bytes of garbage such as "...roc%2Fre", or "@" if another value comes first, and lstat() of it fails with ENOENT. Expected: to skip it, as is done if encode_regname() fails.
- Fix: On ERROR_MORE_DATA, advance the position, reset buf_size and `goto retry`, as after a failed encode_regname(). exists() must not compare `buf` in that case, either.
- Run: `./run fhandler-registry/longname.c`
- Printed:

		BUG: length 256: readdir() returned a name of 1 bytes, "@", lstat(): No such file or directory

## Keys and values with emoji in their names get wrong names from readdir()

- Line 174, medium, ran on Windows.
- Problem: encode_regname() converts one UTF-16 unit at a time, each with a fresh conversion state. So the first half of a surrogate pair gives nothing, and the second half becomes three bytes of invalid UTF-8. The listed name doesn't lead back to the key.
- Example: A key named "a" + U+1F600: readdir() returns "a\xed\xb8\x80" instead of "a\xf0\x9f\x98\x80", and stat() of that fails with ENOENT. With the right name, stat() works.
- Fix: Pass both units to sys_wcstombs() at once if src[si] is a high surrogate and src[si + 1] a low one, and then skip the second.
- Run: `./run fhandler-registry/emoji.c`
- Printed:

		BUG: readdir() returned "a\xed\xb8\x80", expected "a\xf0\x9f\x98\x80"; stat() of it: No such file or directory

## open() with O_RDWR succeeds on read-only registry keys and values

- Line 842, medium, ran on Windows. The list has it at winsup/cygwin/fhandler/proc.cc:321, because [that file](../fhandler-proc/bugs.md) has the same bug.
- Problem: open() tests `flags & O_WRONLY`, but O_RDWR is 2 and O_WRONLY is 1, so O_RDWR passes all three checks (lines 776, 811 and 842). A program learns only from write() that it can't write, and can open directories for writing.
- Example: open("/proc/registry/HKEY_USERS", O_RDWR) returns a descriptor, expected EISDIR. For a value it does too, expected EROFS, as with O_WRONLY. write() then fails with EACCES.
- Fix: Test (flags & O_ACCMODE) != O_RDONLY in all three places.
- Also in: fhandler/proc.cc, fhandler/process.cc, fhandler/procnet.cc, fhandler/procsysvipc.cc
- Run: `./run fhandler-registry/rdwr.c`
- Printed:

		BUG: /proc/registry/HKEY_USERS: O_WRONLY: Is a directory; O_RDWR: success, expected EISDIR; then write(): Permission denied

## lseek() fails after dup() of a value below HKEY_CLASSES_ROOT

- Line 1108, low, ran on Windows.
- Problem: Windows marks handles below HKEY_CLASSES_ROOT with bit 1, which makes it merge the keys of the user and the machine. DuplicateHandle() returns a handle without that bit, which only refers to the user's part. lseek() reads the value again with that handle, and doesn't find a value that only the machine's part has. That happens if the key exists in both parts.
- Example: fd = `open("/proc/registry/HKEY_CLASSES_ROOT/*/AlwaysShowExt"`, O_RDONLY); lseek(dup(fd), 0, SEEK_SET) returns -1 with ENOENT, expected 0. The same happens to a program whose stdin bash redirects from such a file.
- Fix: In dup(), copy the lowest two bits of the original handle to the new one; the kernel ignores them. The same is needed after fork() with O_CLOEXEC, which duplicates the handle, too.
- Run: `T=60 ./run fhandler-registry/hkcrdup.c`
- Printed:

		BUG: /proc/registry/HKEY_CLASSES_ROOT/*/AlwaysShowExt: lseek() of the descriptor: 0, of its dup(): -1 (No such file or directory), expected 0

## The beginning of a root key's name works like the whole name, and leaks handles

- Line 1089, low, ran on Windows.
- Problem: open_key() compares only as many characters as the path component has, so each beginning of a name matches. The loop doesn't stop at a match, either: for "HKEY_C" it opens HKEY_CLASSES_ROOT, HKEY_CURRENT_CONFIG and HKEY_CURRENT_USER, uses the last one, and never closes the others.
- Example: stat("/proc/registry/HKEY_L/SOFTWARE") returns 0, although "/proc/registry/HKEY_L" doesn't exist. Expected: ENOENT.
- Fix: Compare the whole component with the name (compute its length before skipping the slash, and check that registry_listing[i] ends there), and leave the loop at the first match.
- Run: `./run fhandler-registry/prefix.c`
- Printed:

		BUG: stat("/proc/registry/HKEY_L/SOFTWARE") returned 0 (No error), expected -1 (No such file or directory)

## A value that grows while open() reads it appears as an empty file

- Line 959, low, ran on Windows.
- Problem: fill_filebuf() asks for the size first, then for the data. If the value has grown in between, the second call fails with ERROR_MORE_DATA, and fill_filebuf() sets errno but returns true. So open() succeeds, and the file is empty.
- Example: One thread keeps setting a value to 100 and 60000 bytes in turn, another one opens and reads it: 367 of 3000 times it was empty, although it never is. Expected: 100 or 60000 bytes.
- Fix: On ERROR_MORE_DATA, free the buffer and try again with the new size. Return false for other errors.
- Run: `T=60 ./run fhandler-registry/growing.c`
- Printed:

		BUG: of 3000 times, open() failed 0 times, and the value, which always has 100 or 60000 bytes, was empty 367 times

## A REG_MULTI_SZ value is cut off at the first empty string

- Line 298, low, ran on Windows.
- Problem: multi_wcstombs() stops at the first empty string, although the size of the data tells that more follows. Windows itself writes such values: in PendingFileRenameOperations, an empty string means that the file before it gets deleted. So only the first entry can be read, and st_size is too small, too.
- Example: A value with the strings "old1", "", "old2", "" reads as "old1\0\0", 6 bytes. Expected: all 13 bytes, as `reg query` and RegQueryValueEx() have all strings.
- Fix: Remove the special case for an empty string, and go on until nwc characters have been converted.
- Run: `./run fhandler-registry/multihole.c`
- Printed:

		BUG: read() returned 6 bytes, "old1\0\0", expected 13, "old1\0\0old2\0\0\0"

## A value named A\B is taken for the subkey B of subkey A

- Line 1068, low, ran on Windows.
- Problem: open_key() decodes "A%5CB" to "A\B" and passes it to RegOpenKeyExW(), which takes the backslash as a separator. Names of keys can't contain one, so this can only be a value. key_exists() has the same problem.
- Example: A key with the value "A\B" and the subkey A\B: readdir() lists "A%5CB" as a file, but lstat() says it is a directory, and read() fails with EISDIR. Also, "/proc/registry/HKEY_LOCAL_MACHINE/SOFTWARE%5CMicrosoft" exists as a directory.
- Fix: In open_key(), fail with ENOENT if a component that is to be opened as a key contains a backslash. Let key_exists() return false for such names.
- Run: `./run fhandler-registry/backslash.c`
- Printed:

		BUG: readdir(): "A%5CB", d_type file; lstat(): a directory; read(): -1 Is a directory

## A string value without data reads as one random byte

- Line 971, low, ran on Windows.
- Problem: For a REG_SZ value with 0 bytes of data, fill_filebuf() allocates 1 byte for the terminating NUL. But sys_wcstombs() writes nothing if it has nothing to convert. So the file contains a byte of memory that was freed before.
- Example: RegSetValueExW (key, L"empty", 0, REG_SZ, "", 0), then reading the file returns e.g. 'o'. Expected: a NUL byte.
- Fix: Set filebuf[bufalloc - 1] = '\0' after the conversion of a string.
- Run: `./run fhandler-registry/empty.c`
- Printed:

		BUG: an empty REG_SZ value reads as 1 byte(s): 0x6f 'o', expected 0x00 or nothing

## readdir() can return "@%val" instead of "@" in a key with many subkeys

- Line 681, low, ran on Windows.
- Problem: readdir() appends "%val" if the hash of a value's name is in the table of subkey names and key_exists() finds such a key. For the default value the name is empty, and RegOpenKeyExW() with an empty name opens the key itself, so key_exists() always says yes. About one in 4096 subkeys has the same table entry as the empty name.
- Example: A key with the subkey "60826" and a default value: readdir() returns "@%val", expected "@".
- Fix: Check buf[0] before calling key_exists().
- Run: `./run fhandler-registry/atval.c`
- Printed:

		BUG: next to subkey "60826", readdir() returned "@%val" for the default value, expected "@"

## Characters U+F080 to U+F0FF in the data of a value read as invalid bytes

- Line 971, low, ran on Windows.
- Problem: fill_filebuf(), fstat() and multi_wcstombs() convert the data with sys_wcstombs(), which is for file names. It turns characters of the private use area, where Cygwin keeps bytes that are not allowed in file names, back into single bytes. Symbol fonts use the same characters for bullets and icons.
- Example: A REG_SZ value with U+F0B7 reads as the single byte b7, which is invalid UTF-8. Expected: ef 82 b7.
- Fix: Use sys_wcstombs_no_path() for the data of values, in all places.
- Run: `./run fhandler-registry/privuse.c`
- Printed:

		BUG: U+F0B7 reads as b7 00, expected ef 82 b7 00

## What else was checked

I read the whole file with its helpers and callers; the fork hasn't changed it, and it is the same in upstream's main of today, so every bug here is upstream's and unfixed. These suspicions were wrong: open() can't reach RegQueryValueEx (HKEY_PERFORMANCE_DATA, "Add"), because path_conv already fails for names that exists() doesn't know; for the same reason a failed open() leaks no value_name; O_CLOEXEC, the 32-bit views, access(), seekdir() in small keys and the "Classes" symlink work. I left out what all of /proc shares and whose cause is elsewhere: d_ino of readdir() differs from st_ino (not traced further), pread() fails, and dup() doesn't share the position. I couldn't settle how often real keys exceed the limits: in the fresh VM the largest has 1599 values and 26183 subkeys.
