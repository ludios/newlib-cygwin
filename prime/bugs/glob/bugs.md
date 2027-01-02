# Bugs found in winsup/cygwin/glob.cc

[README.md](../README.md) explains this.

## glob() crashes if a pattern contains "[]" or "[!]" without another "]"

- Line 503, high, ran on Windows.
- Problem: The search for the closing bracket also accepts a "]" in the first place, but the loop that copies the bracket's contents takes that one as an ordinary character and looks for another. So it runs past the end of the pattern, and copies whatever is on the stack beyond the end of patbuf, until it crashes. Any Cygwin program also crashes before main() if cmd.exe or another Windows program gives it such an argument, because the DLL expands arguments with glob().
- Example: glob ("a[]", GLOB_NOCHECK, NULL, &g) gets SIGSEGV; expected: 0 and "a[]", as on Linux. Also "[]", "[!]", "x[]y" and "[][:alpha:]". From cmd.exe, printf.exe %s a[] ends with 0xC0000005 and prints nothing.
- Fix: In the condition of the search loop, don't stop at a "]" in the first place: (`*qpatrbsrch` != RBRACKET || qpatrbsrch == qpatnext) && `*qpatrbsrch` != EOS. With this, a Linux build with ASan and UBSan had no error and gave glibc's results for 800,000 random patterns of brackets.
- Run: `./run glob/bracket.c`
- Printed:

		BUG: glob ("a[]", GLOB_NOCHECK): killed by signal 11; expected: returned 0, "a[]"

## glob() cuts off patterns after 8186 characters, and so long arguments from Windows programs

- Line 257, high, ran on Windows.
- Problem: glob() copies the pattern into an array of 8192 characters, and when that is full, goes on with the part that it has, without an error. The DLL passes each argument that contains a quote, ?, `*`, [, ( or a brace through glob() with GLOB_NOCHECK if the parent isn't a Cygwin program. So a quoted argument of more than 8186 characters silently loses its end.
- Example: A Windows program starts a Cygwin program with CreateProcessW() and a quoted argument of 10000 characters, as in bash.exe -c "long script": argv[1] has 8186 characters; expected: 10000. Also glob (10000 * 'x', GLOB_NOCHECK) returns a string of 8191 characters.
- Fix: Allocate the pattern buffers in glob(), globexp2() and glob0() by the length of the pattern, and treat a path that is too long as no match. FreeBSD returns the original pattern instead, but then globify() in dcrt0.cc would have to remove the backslashes itself.
- Run: `./run glob/longarg.c`
- Printed:

		BUG: the child got an argument of 8186 characters; expected: 10000

## glob() with GLOB_BRACE drops everything from an unmatched "{" on

- Line 351, high, ran on Windows.
- Problem: If a "{" has no partner, globexp2() calls glob0() with patbuf, which only has the part before the brace, instead of the whole pattern. So glob() finds other files, or returns a shortened pattern. This also hits arguments from cmd.exe and other Windows programs: rm.exe a{b would get the argument a.
- Example: With the files "a" and "a{b", glob ("a{b", GLOB_BRACE, NULL, &g) returns "a"; expected: "a{b". With GLOB_NOCHECK, "{" becomes an empty string. From cmd.exe, printf.exe [%s] a{b prints [a].
- Fix: Call glob0 (pattern, pglob, limit) there, as FreeBSD does now.
- Run: `./run glob/brace.c`
- Printed:

		BUG: glob ("a{b", GLOB_BRACE) returned 0 and "a"; expected: 0 and "a{b"

## glob() with GLOB_BRACE returns 0 if nothing matches, and hides all errors

- Line 410, medium, ran on Windows.
- Problem: globexp2() ignores what globexp1() returned for each alternative, and always sets the result to 0. So a program that checks the return value and then uses gl_pathv[0] dereferences a null pointer. GLOB_ABORTED and GLOB_NOSPACE get lost, too.
- Example: glob ("nonexistent.{c,h}", GLOB_BRACE, NULL, &g) returns 0 with gl_pathc 0 and gl_pathv NULL; expected: GLOB_NOMATCH.
- Fix: Return at once if an alternative fails with anything but GLOB_NOMATCH. At the end, glob() should return GLOB_NOMATCH if gl_pathc hasn't grown; FreeBSD has globexp0() and globfinal() for that.
- Run: `./run glob/bracenomatch.c`
- Printed:

		BUG: glob ("nonexistent.{c,h}", GLOB_BRACE) returned 0, gl_pathc 0, gl_pathv 0x0; expected: -3 (GLOB_NOMATCH)

## glob() ignores GLOB_ERR without an errfunc, and calls errfunc for regular files

- Line 731, medium, ran on Windows.
- Problem: If opendir() fails, GLOB_ERR is only looked at inside "if (pglob->gl_errfunc)", so without an errfunc it does nothing. With one, ENOTDIR also counts as an error, so each regular file that matches a part of the pattern before a slash calls errfunc, or makes glob() fail with GLOB_ERR.
- Example: For a directory without permissions, glob (`"noperm/*"`, GLOB_ERR, NULL, &g) returns GLOB_NOMATCH; expected: GLOB_ABORTED. With a file "a" and a directory "dir", glob (`"*/*"`, GLOB_ERR, errfunc, &g) returns GLOB_ABORTED because of "a/"; expected: 0 and "dir/x".
- Fix: Return 0 first if errno is ENOTDIR. Then return GLOB_ABORTED if there is an errfunc and it returns nonzero, or if GLOB_ERR is set, whether or not there is an errfunc.
- Run: `./run glob/globerr.c`
- Printed:

		BUG: glob ("noperm/*", GLOB_ERR, NULL) returned -3; expected: -2 (GLOB_ABORTED)

## GLOB_TILDE doesn't work if the home directory has non-ASCII characters

- Line 467, medium, ran on Windows.
- Problem: globtilde() copies the bytes of the home directory into the array of 32-bit characters one by one, instead of decoding them, and as char is signed, each byte above 0x7f becomes something like 0xffffffc3. That can't be converted back, so nothing is found. The name in ~user has the opposite problem: each character is cut to one byte before getpwnam().
- Example: With HOME=/tmp/Jürgen, glob ("~/x", GLOB_TILDE, NULL, &g) returns GLOB_NOMATCH although the file exists; expected: 0 and "/tmp/Jürgen/x". The DLL also uses GLOB_TILDE for arguments from Windows programs, e.g. cat.exe ~/x.
- Fix: Convert the user name with g_Ctoc() before getpwnam(), and the home directory with mbrtowi(), as FreeBSD does now.
- Run: `./run glob/tilde.c`
- Printed:

		BUG: C.UTF-8: glob ("~/x", GLOB_TILDE) returned -3 and ""; expected: 0 and "/tmp/globSlq1nL/Jürgen/x"

## glob() leaves out files whose names aren't valid in the charset

- Line 764, medium, ran on Windows.
- Problem: For a byte that mbrtowi() can't decode, glob3() stores the signed char, e.g. 0xfffffffc. g_Ctoc() can't convert that back, so lstat() is never called, and the file is silently left out. The comment at the top says that such names are handled.
- Example: In C.UTF-8, with the files "gr\xfc\xdfe.txt" (a Latin-1 name, e.g. from an old archive) and "x.txt", glob (`"*.txt"`, 0, NULL, &g) returns 1 name; expected: 2, as on Linux. readdir() returns both.
- Fix: Store (unsigned char) `*sc` together with a bit that marks it as a raw byte, and let g_Ctoc() write characters with that bit as one byte. FreeBSD's version without a mark would turn 0xfc into a valid "ü" here.
- Run: `./run glob/badname.c`
- Printed:

		BUG: glob ("*.txt") returned 0 and 1 names; expected: 0 and 2; readdir () finds 2, one of which is "gr\xfc\xdfe.txt": 1

## With GLOB_NOCHECK, glob() returns the pattern without its backslashes and braces

- Line 613, medium, ran on Windows.
- Problem: If nothing matches, glob() must return the pattern itself, but it returns its internal copy, from which backslashes have been removed and in which braces have been expanded. So a program that has passed a name with backslashes or braces gets back something else. Arguments from cmd.exe change, too: git.exe show HEAD@{1} gets HEAD@1, and xargs.exe -I{} gets -I.
- Example: glob (`"non\\existent"`, GLOB_NOCHECK, NULL, &g) returns "nonexistent"; expected: `"non\\existent"`, as on Linux. With GLOB_BRACE | GLOB_NOCHECK, "nonexistent{x}" becomes "nonexistentx".
- Fix: Pass the original string down and add a copy of it if nothing has matched, as FreeBSD does now. globify() in dcrt0.cc relies on the removal of the backslashes, so it then has to do that itself, and perhaps expand {a,b} without matches. cmdline.sh in the same directory shows the effects on arguments from cmd.exe.
- Run: `./run glob/nocheck.c`
- Printed:

		BUG: glob ("non\existent", GLOB_NOCHECK) returned 0 and "nonexistent"; expected: 0 and "non\existent"

## glob() takes "^" in "[^a]" literally, so it returns the opposite files

- Line 501, medium, ran on Windows.
- Problem: Only "!" negates brackets in glob(). On Linux, and in Cygwin's own fnmatch(), "^" does the same. POSIX leaves it open, but a program from Linux silently gets exactly the files that it wanted to exclude.
- Example: With the files "a" and "b", glob ("[^a]", 0, NULL, &g) returns "a"; expected: "b", as on Linux.
- Fix: Treat an unquoted "^" after "[" like NOT in the three comparisons in glob0().
- Run: `./run glob/caret.c`
- Printed:

		BUG: glob ("[^a]") returned 0 and "a"; expected: 0 and "b"; fnmatch ("[^a]", "b") returned 0

## glob() practically never returns for many stars and a long repetitive name

- Line 865, medium, ran on Windows.
- Problem: match() calls itself for each `"*"` and tries all positions again for each of them, so the time grows exponentially with the number of stars. Meanwhile, Ctrl+C doesn't end the program either, because signals wait until the DLL returns; only SIGKILL does.
- Example: With a file whose name is 100 times "-", glob (`"*-*-*-*-*-*-*-*-*-*.txt"`, 0, NULL, &g) doesn't return; expected: GLOB_NOMATCH at once, as on Linux and as Cygwin's fnmatch() does. With 60 times "a", `"*a*a*a*a*a*a*a*b"` takes 8.6 s, and each further `"*a"` about 8 times as long.
- Fix: Go back only to the last star, without recursion, as FreeBSD's match() does now with nextp and nextn.
- Run: `T=60 ./run glob/stars.c`
- Printed:

		BUG: glob ("*-*-*-*-*-*-*-*-*-*.txt") didn't return within 8 s, and SIGINT didn't end it; expected: returns at once

## glob() with GLOB_BRACE overflows the stack with about 60 pairs of braces

- Line 317, low, ran on Windows.
- Problem: globexp2() calls itself through globexp1() for each pair of braces, and has an array of 32 KB on the stack each time. The main thread has 2 MB, so about 60 pairs end the program without a message, with status 127. Threads with smaller stacks allow even fewer.
- Example: glob ("nonexistent" + 60 * "{x}", GLOB_BRACE, NULL, &g) ends the process with status 127; expected: it returns, as on Linux with 1300 pairs.
- Fix: Allocate patbuf in globexp2() with malloc() and the length of the pattern, which would also help against the cut patterns.
- Run: `./run glob/manybraces.c`
- Printed:

		BUG: after glob () with 60 * "{x}" and GLOB_BRACE, waitpid () got status 0x7f00; expected: 0x2a00

## With HOME=/, glob() expands "~/tmp" to "//tmp", a network server

- Line 467, low, ran on Windows.
- Problem: globtilde() puts the rest of the pattern, which begins with a slash, after the home directory. If that is "/", the path begins with two slashes, which means a network server on Cygwin. So the file isn't found, and the search for the server takes seconds.
- Example: With HOME=/, glob ("~/tmp", GLOB_TILDE, NULL, &g) returns GLOB_NOMATCH after 3 s; expected: 0 and "/tmp" at once, as on Linux.
- Fix: Leave out a slash at the end of the home directory if the rest of the pattern begins with one.
- Run: `./run glob/homeroot.c`
- Printed:

		BUG: glob ("~/tmp", GLOB_TILDE) with HOME=/ returned -3 and "" after 3 s; expected: 0 and "/tmp"

## glob() takes brackets like "[[:]" literally, so they don't match

- Line 199, low, ran on Windows.
- Problem: If "[:", "[." or "[=" inside of brackets has no end, check_classes_expr() returns EOS, and glob0() takes the whole bracket expression as ordinary text. POSIX leaves this open, but glibc, bash and Cygwin's own fnmatch() take the inner "[" as an ordinary character for "[[:]" and "[[=]".
- Example: With a file "x[1", glob ("x[[:]1", 0, NULL, &g) returns GLOB_NOMATCH; expected: 0 and "x[1", as on Linux. The same with "a[[=]b" and a file "a=b".
- Fix: In check_classes_expr(), if the end is missing, set cptr back to the "[" and return LBRACKET, so that it is an ordinary character.
- Run: `./run glob/classopen.c`
- Printed:

		BUG: glob ("x[[:]1") returned -3 and ""; expected: 0 and "x[1"; fnmatch () returned 0

## CYGWIN=glob:ignorecase has no effect on characters in brackets

- Line 918, low, ran on Windows.
- Problem: match() only ignores case for ordinary characters. Characters and ranges in brackets are still compared exactly, although the documentation says that matching is case-insensitive with this option.
- Example: With CYGWIN=glob:ignorecase and a file Abc.txt, a Windows program starts a Cygwin program with the argument `[a]*`. It gets `"[a]*"`; expected: "Abc.txt", as with `a*`.
- Fix: If ignore_case_with_glob is set, compare the contents of the brackets with both the lower-case and the upper-case form of the character, and take it as matched if either fits.
- Run: `./run glob/ignorecase.c`
- Printed:

		BUG: [a]* became "[a]*"; expected: "Abc.txt"

## glob() sets errno to 0

- Line 727, low, ran on Windows.
- Problem: glob3() sets errno to 0 before it opens a directory, and never restores it. POSIX says that no function sets errno to 0. A program that looks at an earlier error after calling glob() loses it.
- Example: errno = E2BIG; glob (`"/b*"`, 0, NULL, &g); errno is 0 afterwards; expected: still E2BIG, as on Linux.
- Fix: Save errno before line 727 and restore it if it is still 0 at the end, as FreeBSD does now. Line 813 should set a real error such as E2BIG.
- Run: `./run glob/errno0.c`
- Printed:

		BUG: glob () returned 0, and then errno is 0; expected: 7

## GLOB_LIMIT lets glob() return one name more than gl_matchc allows

- Line 812, low, ran on Windows.
- Problem: globextend() compares the number of names before it adds the new one, and with > instead of >=. So glob() returns up to gl_matchc + 1 names, and succeeds if there are exactly that many.
- Example: With 3 files and g.gl_matchc = 2, glob (`"*"`, GLOB_LIMIT, NULL, &g) returns 0 and 3 names; expected: GLOB_NOSPACE and 2 names, as FreeBSD's manual and current code say.
- Fix: Use >= instead of > in the comparison.
- Run: `./run glob/limit.c`
- Printed:

		BUG: glob ("*", GLOB_LIMIT) with gl_matchc = 2 and 3 files returned 0 and 3 names; expected: -1 and 2

## What else was checked

I read all of glob.cc, its helpers and its caller globify() in dcrt0.cc, compared it with FreeBSD's current version, and compared a Linux build of it with glibc on millions of random patterns; the file is the same as upstream's. These suspicions were wrong: a heap overflow with names that aren't ASCII in the C locale (Cygwin passes single bytes through there), and faults in GLOB_MARK, GLOB_DOOFFS, GLOB_APPEND, GLOB_ALTDIRFUNC, escaping, emoji, [[:class:]], [[=x=]] or ranges. I left out that a pattern with invalid bytes matches nothing even with GLOB_NOCHECK, since a comment in the file says so, though Linux and today's FreeBSD differ. I didn't try the fixes in a changed DLL, and didn't check collating elements of several letters, such as Czech `\"ch\"`.
