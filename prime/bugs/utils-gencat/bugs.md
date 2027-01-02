# Bugs found in winsup/utils/gencat.c

[README.md](../README.md) explains this.

## gencat silently loses the first 1024 bytes of lines that are longer than 1023 bytes

- Line 305, high, ran on Windows.
- Problem: When a line fills the buffer, get_line() doubles it with xrealloc(), but then sets cptr to the start of the buffer instead of to where it was. What comes next overwrites what was already read, so the first BUFSIZ (1024) bytes are lost. If the long line holds a whole message, its number is lost as well, and the message is dropped.
- Example: A message file with `"1 start\" and then a continuation line of 1500 bytes: the message has 481 bytes instead of 1505, with exit status 0 and no warning. "`1 " followed by 1500 bytes on one line: the message is missing, with a misleading warning and exit status 0. Linux stores all 1505 and 1500 bytes, and POSIX allows lines of LINE_MAX (2048) bytes.
- Fix: Save the offset cptr - curline before xrealloc(), and set cptr to curline plus that offset afterwards.
- Run: `./run utils-gencat/longline.sh`
- Printed:

		BUG: message has 481 bytes (expected 1505), exit status 0, stderr ''

## gencat rejects every message file without $set, because NL_SETD is 0

- Line 541, high, ran on Windows.
- Problem: Without a $set line, messages belong to the default set NL_SETD, so MCParse() calls MCAddSet (NL_SETD). But winsup/cygwin/include/nl_types.h line 80 defines NL_SETD as 0 (from FreeBSD), and MCAddSet() refuses 0 and ends the program. In NetBSD, where gencat.c comes from, and in glibc, NL_SETD is 1.
- Example: printf '1 hello\n' > ns.msg; gencat ns.cat ns.msg fails with "setId's must be greater than zero" and exit status 1. Linux creates the catalog, with the message in set 1. For the same reason, catgets (catd, NL_SETD, 1, "x") can't find a message in any catalog that gencat can make.
- Fix: Define NL_SETD as 1 in winsup/cygwin/include/nl_types.h, as NetBSD and glibc do. Changing only gencat.c isn't enough, because programs pass NL_SETD to catgets().
- Run: `./run utils-gencat/noset.sh`
- Printed:

		BUG: gencat ns.cat ns.msg: exit status 1 (expected 0): gencat: setId's must be greater than zero on line 1, ns.msg

## gencat: messages after $delset go into freed memory or into a wrong set

- Line 490, medium, ran on Windows.
- Problem: For $delset, MCParse() sets setid to the deleted set, so a message that follows without its own $set no longer selects the default set. It goes to curSet instead, which is the last set of the existing catalog. If that is the deleted set, MCDelSet() has freed it, so MCAddMsg() reads and writes freed memory and the message is lost. Otherwise the message replaces one of an unrelated set.
- Example: The catalog has message 1 in set 1, and the message file is "$delset 1", "1 new". gencat exits with 0, but the catalog is empty. If the catalog also has a set 2, "new" replaces message 1 of set 2. Linux puts "new" into set 1, the default set, both times.
- Fix: Use a local variable for the number of $delset instead of setid. If MCDelSet() frees curSet, set curSet to NULL, and make MCParse() select a set again before the next message (setid = 0). This needs NL_SETD to be 1, too.
- Run: `./run utils-gencat/delset.sh`
- Printed:

		BUG: gencat exited with 0, but the new message is not in the catalog (20 bytes, expected 48). Also, gencat.c built on Linux with AddressSanitizer: heap-use-after-free in MCAddMsg gencat.c:811, freed by MCDelSet gencat.c:859

## gencat exits with 0 and prints nothing if it can't write the catalog

- Line 753, medium, ran on Windows.
- Problem: MCWriteCat() ignores the result of write(), and main() then calls exit(0). An existing catalog has already been truncated by then. So if the disk is full, its old messages are lost, the new file is incomplete, and neither the user nor make notices.
- Example: gencat - df.msg > /dev/full: exit status 0 and no message. On Linux: "No space left on device" and exit status 1.
- Fix: Compare the result of write() with msgcat_size, and call err (1, ...) if it is different.
- Run: `./run utils-gencat/devfull.sh`
- Printed:

		BUG: gencat - df.msg > /dev/full: exit status 0 (expected 1), stderr ''

## gencat removes all leading blanks of a message, not only the separator

- Line 526, medium, ran on Windows.
- Problem: MCParse() skips the blank after the message number with wskip(), which skips all white space. POSIX says that a single blank separates the fields, and that any other blanks belong to the next field. So indented messages silently lose their indentation, and a message of only blanks becomes empty.
- Example: The line "1 indented" (three spaces) stores "indented". Linux stores " indented".
- Fix: After cskip(), skip exactly one character instead of calling wskip(): if (`*cptr`) { ++cptr; if (`!*cptr`) { MCAddMsg (msgid, ""); continue; } }.
- Run: `./run utils-gencat/spaces.sh`
- Printed:

		BUG: text is 'indented' (expected '  indented')

## gencat writes a corrupt catalog on a text mount

- Line 179, medium, ran on Windows.
- Problem: The catalog is a binary file, but gencat opens it without O_BINARY. On a mount with the option "text", Cygwin writes each byte 0x0a as 0x0d 0x0a. Lengths and offsets that contain the byte 10 get shifted that way, and so does every newline in a message.
- Example: A message of 9 characters has the length 10 in the catalog. With "mount -o text ... /txt", gencat /txt/txt.cat tm.msg writes 55 bytes instead of 54 and exits with 0. Afterwards gencat itself calls the file corrupt, and in another test with such a catalog, catgets() crashed with a segmentation fault.
- Fix: Add O_BINARY to both open() calls for catfile, and call setmode (STDOUT_FILENO, O_BINARY) if catfile is "-".
- Run: `./run utils-gencat/textmount.sh`
- Printed:

		BUG: catalog on a text mount has 55 bytes (expected 54); gencat itself says: gencat: corrupt message catalog: message header

## gencat leaves an empty catalog behind if it fails

- Line 179, low, ran on Windows.
- Problem: main() creates the catalog before it opens and parses the message files. If a message file is missing or has a fatal error, an empty file with a new time stamp stays behind. A second run of make then thinks that the catalog is up to date, and catopen() fails with EINVAL on the empty file. The version before commit 55a8cbc59525 opened the catalog last.
- Example: gencat lo.cat missing.msg: exit status 1, but lo.cat exists with 0 bytes. Linux creates no file.
- Fix: First try to open an existing catalog with O_RDWR and read it. If there is none, only create it after all message files have been parsed, right before MCWriteCat().
- Run: `./run utils-gencat/leftover.sh`
- Printed:

		BUG: exit status 1, but lo.cat exists with 0 bytes (expected: no file)

## gencat doesn't accept "-" for stdin together with other message files

- Line 200, low, ran on Windows.
- Problem: main() only understands "-" if it is the only message file. As the first of several, it leads to the usage message, and as a later one, gencat tries to open a file named "-". POSIX says that "-" means standard input for each msgfile operand, and gencat's own usage line, "catfile [msgfile|- ...]", says so, too.
- Example: printf '$set 2\n1 two\n' | gencat da.cat da.msg - fails with "Unable to read -: No such file or directory" and exit status 1. gencat da.cat - da.msg prints the usage. Linux merges both inputs in both cases.
- Fix: Check for "-" inside the loop over the message files, and call MCParse (STDIN_FILENO) for it, without closing the descriptor.
- Run: `./run utils-gencat/dash.sh`
- Printed:

		BUG: gencat da.cat da.msg -: exit status 1 (expected 0): gencat: Unable to read -: No such file or directory

## gencat treats a read error in a message file as its end

- Line 310, low, ran on Windows.
- Problem: get_line() handles read() returning -1 like the end of the file. So gencat writes a catalog without the messages that it couldn't read, and exits with 0 without a message.
- Example: gencat re.cat DIRECTORY: read() fails with EISDIR, but gencat prints nothing, writes an empty catalog of 20 bytes, and exits with 0. An error message and exit status 1 are expected. (glibc's gencat is no model here: it hangs.)
- Fix: In get_line(), call err (1, "Unable to read %s", curfile) if buflen is negative.
- Run: `./run utils-gencat/readerr.sh`
- Printed:

		BUG: gencat re.cat DIRECTORY: exit status 0 (expected 1), stderr '', writes a catalog of 20 bytes

## gencat's warnings about stdin name "(null)" or the catalog as the file

- Line 204, low, ran on Windows.
- Problem: main() doesn't set curfile before it parses standard input. So warning() passes NULL to fprintf() for "%s", or, if the catalog already exists, names the catalog as the file with the bad line.
- Example: printf '$set 1\nbad\n' | gencat sn.cat - prints "... on line 2, (null)", and if sn.cat exists, "... on line 2, sn.cat". A name for standard input is expected.
- Fix: Set curfile = "stdin" and lineno = 0 before MCParse (STDIN_FILENO).
- Run: `./run utils-gencat/stdinname.sh`
- Printed:

		BUG: 'gencat: neither blank line nor start of a message id on line 2, (null)', and with an existing catalog 'gencat: neither blank line nor start of a message id on line 2, sn.cat' (expected: a name for stdin)

## What else was checked

I read all of gencat.c, msgcat.c and nl_types.h, compared gencat.c with today's NetBSD, FreeBSD and OpenBSD versions (NetBSD's is identical except for the `__dead` macro), and ran every reported case on Windows, and most of them also with glibc's gencat. Escapes, quoting, continuation lines, the sizes of the message buffer, deleting messages and the format that catgets() reads turned out to be right. MCReadCat() doesn't check that the set and message headers of a damaged catalog, or the NUL after its last string, lie within the file; AddressSanitizer shows reads and writes past the buffer on Linux, but on Windows my four crafted catalogs only led to "corrupt message catalog" or were read normally, so I left that out. Set and message numbers above INT_MAX wrap around in atoi(), but glibc's gencat does the same.
