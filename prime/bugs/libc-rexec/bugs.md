# Bugs found in winsup/cygwin/libc/rexec.cc

[README.md](../README.md) explains this.

## rexec() overflows a static buffer if ~/.netrc contains a word of more than 103 characters

- Line 139, medium, ran on Windows.
- Problem: token() copies each word of ~/.netrc into tokval[100] without a length check. The next variable in the DLL is cfile, the pointer to the open file, so from the 104th character on, the word overwrites it and the following getc() uses a wrong FILE. Depending on the characters and the heap, rexec() fails with EFAULT, sends a wrong login with an empty password, or leaves the heap or the lock of malloc() broken, so that the program hangs or aborts.
- Example: ~/.netrc has "machine other.example.com login u password <150 characters>" (such as a long API token for curl or git) before "machine 127.0.0.1 login me password secret". rexec() to 127.0.0.1 then fails with "Bad address", or sends the Windows user name with an empty password, or hangs. Expected: it sends me and secret. glibc 2.44 has the same overflow and crashes with SIGSEGV.
- Fix: In both loops of token(), only store a character while cp < tokval + sizeof tokval - 1. A cut password must not be sent silently, so either make the buffer much larger and give up on longer words with a message, or let it grow.
- Run: `T=60 ./run libc-rexec/longtoken.c`
- Printed:

		BUG: other host's password is 150 times '0', 1 files open: rexec() sends at||cmd; expected: sends me|secret|cmd

## rexec() leaks the socket's descriptor if it can't connect

- Line 353, medium, ran on Windows.
- Problem: If cygwin_connect() fails for any reason other than a refused connection that is tried again, rexec() returns -1 without closing the socket s. The same happens after the last refused attempt. A program that keeps trying an unreachable host runs out of descriptors.
- Example: Call rexec() 10 times for 255.255.255.255, where connect() fails at once. Actual: 10 more descriptors are open afterwards. Expected: 0, as with glibc 2.44. After ECONNREFUSED on 127.0.0.1 port 1, one descriptor stays open, too.
- Fix: Call close (s) between the perror (hp->h_name) and the return (-1), and keep errno.
- Run: `./run libc-rexec/fdleak.c`
- Printed:

		BUG: 10 failed calls of rexec() left 10 descriptors open; expected: 0

## rexec() to localhost ignores the entry "machine localhost" in ~/.netrc

- Line 331, medium, ran on Windows.
- Problem: rexec() only looks for the official name from gethostbyname() in ~/.netrc, not for the name that the caller used, although a comment in ruserpass() says that both are allowed. For "localhost", Windows returns the name of the computer as the official name. So rexec() silently sends the login and password of the "default" entry, or the Windows user name and an empty password.
- Example: ~/.netrc has "machine localhost login me password secret", and the program calls rexec() for "localhost" with NULL as name and password. Actual: it sends the user name "at" and an empty password. Expected: me and secret, as on Linux.
- Fix: Pass the caller's `*ahost` to ruserpass() as well, before it is replaced, and accept an entry that matches either name.
- Run: `./run libc-rexec/localhost.c`
- Printed:

		BUG: with "machine localhost login me password secret", rexec() to localhost sends at||cmd; expected: me|secret|cmd

## rexec() misses the password in ~/.netrc after 16 macros in all calls together

- Line 249, low, ran on Windows.
- Problem: ruserpass() stores the macros (macdef) of ~/.netrc in static arrays, although rexec() never uses them, and never resets macnum. So they add up over all calls in a process. After 16 macros, or 4096 bytes of them, it prints a message to the program's stdout and stops reading the file, and rexec() goes on without what comes after the macro.
- Example: ~/.netrc has "machine 127.0.0.1 login me macdef init", a line "cd /pub", an empty line, and "password secret". The 17th call of rexec() in a process prints "Limit of 16 macros have already been defined" to stdout and sends an empty password. Expected: it sends secret each time, as on Linux. If the macro is the last thing in the entry, only the message on stdout is wrong.
- Fix: Remove macros, macbuf and macnum, and let case MACDEF just skip everything up to the next empty line. Setting macnum = 0 at the start of ruserpass() would be enough for the repeated calls.
- Run: `./run libc-rexec/macros.c`
- Printed:

		BUG: call 17 of rexec() sends me||cmd; expected: me|secret|cmd

## rexec() never frees the login and the password that it read from ~/.netrc

- Line 225, low, ran on Windows.
- Problem: ruserpass() allocates copies of the login (line 208) and the password (line 225) with malloc(). cygwin_rexec() sends them and never frees them, so each call leaks both, and the password stays in memory.
- Example: Call rexec() 100 times with NULL as name and password, and a matching entry in ~/.netrc. Actual: 9600 more bytes are allocated. Expected: 0, as with glibc 2.44.
- Fix: Remember the caller's name and pass at the start, and free those that ruserpass() replaced, after sending them and on each error path.
- Run: `./run libc-rexec/memleak.c`
- Printed:

		BUG: 100 calls of rexec() leave 9600 bytes allocated; expected: 0

## What else was checked

I read all of rexec.cc and the helpers it calls, and compared its behaviour on Windows with glibc 2.44 using a small rexec server; the file is identical in upstream's main of today. These turned out to be fine or the same as on Linux: listen() without bind(), the second connection for stderr, refusals by the server, signals with and without SA_RESTART, and an entry whose password comes before a login that doesn't match. Two out-of-bounds accesses only touch padding in this build, so I didn't report them: the '\0' after a macro name of 9 characters, and the read of macbuf[-1] if the first macro is empty. I only read, and didn't test, that rexec() uses ./.netrc if HOME is unset, where glibc reads no file as far as I remember.
