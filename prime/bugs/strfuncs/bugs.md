# Bugs found in winsup/cygwin/strfuncs.cc

[README.md](../README.md) explains this.

## `_sys_mbstowcs()` loops forever or returns garbage after an incomplete 4-byte UTF-8 sequence

- Line 1197, high, ran on Windows.
- Problem: If a 4-byte UTF-8 sequence is cut after 3 bytes, the function goes back to these 3 bytes and continues, but doesn't reset got_high_surrogate. If the next byte can't start a valid sequence either, it goes back again and again. Without a buffer limit it never ends, and not even SIGKILL ends the process then; with a limit, it copies memory from behind the string into the result.
- Example: open ("a\xF0\x9F\x98\xFF" "b", O_CREAT...) creates a file whose name contains random memory instead of the last bytes, and stat() of the same name fails with ENOENT. openlog() with that string never returns. The same happened with such a value in the environment when a Windows program was started.
- Fix: Set got_high_surrogate = NULL before the `continue` at the end of that branch. A DLL with this change passes the program.
- Run: `./run strfuncs/mbstowcsloop.c`
- Printed:

		BUG: openlog() didn't return within 5 s / BUG: SIGKILL didn't end the process / BUG: stat() of a file just created: No such file or directory, expected: success

## `_sys_mbstowcs()` overflows its buffer with Ctrl-X sequences in charsets other than UTF-8

- Line 1135, medium, ran on Windows.
- Problem: Ctrl-X followed by a 4-byte UTF-8 sequence becomes two wchar_t, but the code doesn't check that the buffer has room for two. If only one element is left, `len` is decremented twice and wraps around to SIZE_MAX, so the rest of the string is written behind the buffer, often one on the stack.
- Example: setlocale (LC_ALL, "en_US.ISO-8859-1"), then getpwnam() of a long name with \x18\xf0\x9f\x98\x80 at offset 256: the process crashes with SIGSEGV, as the array of 257 elements is on the stack. Expected: NULL. Other callers with a limited buffer get strings of the program, too.
- Fix: Before converting the second half of the surrogate pair, leave the loop if len < 2. A DLL with this change passes the program.
- Run: `./run strfuncs/canoverflow.c`
- Printed:

		BUG: getpwnam() of a long name with \x18\xf0\x9f\x98\x80 at 256: status 0xb, expected 0

## mbsnrtowci() mishandles invalid bytes, so fnmatch() fails for names that aren't valid UTF-8

- Line 460, medium, ran on Windows.
- Problem: `bytes` is a size_t, so `bytes > 0` is also true for the errors (size_t) -1 and -2, and the code for invalid input below is never reached. The source pointer goes back by one or two bytes instead, even to before the start of the string, and an uninitialized value is used as the character. fnmatch() then compares garbage.
- Example: In a UTF-8 locale, fnmatch (`"*.txt"`, "r\xe9sum\xe9.txt", 0) returns 1; on Linux 0. Even a string that is compared with itself doesn't match. So `grep -r --include='*.txt'` silently skips files with Latin-1 names (grepinc.sh shows that).
- Fix: Check for (size_t) -1 and (size_t) -2 before `bytes > 0`, so that the existing code for broken input is used. A DLL with this change passes fnmatch.c and grepinc.sh.
- Run: `./run strfuncs/fnmatch.c`
- Printed:

		BUG: fnmatch ("*.txt", "r\xe9sum\xe9.txt", 0) = 1, expected 0

## mbrtoc32() and mbrtoc16() fail if the input ends after 3 of 4 bytes

- Line 297, medium, ran on Windows.
- Problem: After 3 bytes of a 4-byte UTF-8 character, mbrtowc() already returns the high surrogate. mbrtoc32() and mbrtoc16() then need the 4th byte at once, and return -1 with EILSEQ if it isn't there. mbrtoc32() also doesn't check whether the second conversion failed, and then uses the uninitialized w2, so it can report success with the previous character.
- Example: mbrtoc32 (&c, "\xF0\x9F\x98", 3, &st) returns -1, on Linux -2, so a program that reads in blocks or byte by byte can't read emojis. mbrtoc32 (&c, "\xF0\x9F\x98x", 4, &st) right after a valid U+1F600 returns 2 and U+1F600, on Linux -1.
- Fix: If no byte is left after the high surrogate, return -2 and keep the state. At the next call, compute the high surrogate again from the 3 bytes in the state; and return -1 if the second mbrtowc() returns -1.
- Run: `./run strfuncs/split.c`
- Printed:

		BUG: mbrtoc32 (&c, "\xf0\x9f\x98", 3, &st) = -1, c = 0xd83d, expected -2

## File names are converted with the program's locale, not the environment's charset as documented

- Line 965, medium, ran on Windows.
- Problem: setup-locale.xml says that Cygwin converts file names with the charset of LC_ALL, LC_CTYPE or LANG for the whole life of a process, also if the program never calls setlocale(). Since d16a56306d63 (2016), `_sys_wcstombs()`, and sys_mbstowcs() in local_includes/wchar.h, use the current locale of the program or thread instead. That is UTF-8 if the program doesn't call setlocale(), while argv and the environment are still in the other charset.
- Example: With LANG=en_US.ISO-8859-1, a program without setlocale() can't open the file \xe4.txt that it gets in argv: ENOENT, expected success. `dash -c "cat *"` prints "No such file or directory" for that file.
- Fix: Use the conversion functions in cygheap->locale again in `_sys_wcstombs()` and sys_mbstowcs(), as before d16a56306d63, which means storing wctomb there, too. Not tried.
- Also in: local_includes/wchar.h
- Run: `./run strfuncs/envcharset.c`
- Printed:

		BUG: open (argv[1]) without setlocale(): No such file or directory, expected: success

## `_sys_wcstombs()` loses lone high surrogates, skips the next character, and reads beyond the string

- Line 1018, medium, ran on Windows.
- Problem: If a file name ends with a high surrogate, e.g. because a Windows program has cut it within an emoji, the surrogate is only remembered and never written. In charsets other than UTF-8 and GB18030, the character after a lone one is skipped, too, and if that is the final null, the conversion continues with the memory behind the string. In GB18030, each later character gets a Ctrl-X in front.
- Example: A file foo\xD83D made with CreateFileW(): readdir() returns "foo", and stat() of that fails, or finds another file with this name. In ISO-8859-1, foo\xD83Dbar.txt becomes fooar.txt, and cygwin_conv_path (CCP_WIN_W_TO_POSIX, `L"C:\\foo\xd83d\0SECRET")` returns /cygdrive/c/fooSECRET. In the middle of a name, UTF-8 works.
- Fix: Look at the next wchar_t before converting a high surrogate. If it isn't a low surrogate or doesn't exist, write the 3 bytes of the lone one at once (after a Ctrl-X if the charset isn't UTF-8), and consume nothing else. A DLL with this change passes the program.
- Run: `./run strfuncs/lonesurr.c`
- Printed:

		BUG: C.UTF-8: file foo\xd83d: readdir() returned foo, stat() of that: No such file or directory, expected: success

## Without setlocale(), readdir() returns another name than the one created, if it's invalid UTF-8

- Line 993, medium, ran on Windows.
- Problem: Bytes that aren't valid UTF-8 are stored as U+F080 to U+F0FF in file names, and `_sys_wcstombs()` only turns them back if MB_CUR_MAX > 1. In the "C" locale MB_CUR_MAX is 1, although the conversion uses UTF-8 there, too. So each such byte becomes 3 other bytes.
- Example: A program that doesn't call setlocale() creates "r\xe9sum\xe9.txt". readdir() returns "r\xef\x83\xa9sum\xef\x83\xa9.txt", so strcmp() with the original name fails. On Linux, and here in C.UTF-8, the name comes back unchanged.
- Fix: Change the condition to (MB_CUR_MAX > 1 || f_wctomb == `__utf8_wctomb)`. A DLL with this change passes the program.
- Run: `./run strfuncs/clocale.c`
- Printed:

		BUG: no setlocale(): created r\xe9sum\xe9.txt, readdir() returned r\xef\x83\xa9sum\xef\x83\xa9.txt

## c8rtomb() and mbrtoc8() aren't exported, so programs that use them can't be linked

- Line 178, medium, ran on Windows.
- Problem: strfuncs.cc defines both functions, uchar.h declares them, and the documentation and the release notes of 3.5.0 list them as new functions. But cygwin.din, which needs the fix, only has c16rtomb, c32rtomb, mbrtoc16 and mbrtoc32.
- Example: Linking a program that calls mbrtoc8() fails with "undefined reference to `mbrtoc8'", and dlsym (RTLD_DEFAULT, "mbrtoc8") returns NULL. With glibc, both functions work.
- Fix: Add `c8rtomb NOSIGFE` and `mbrtoc8 NOSIGFE` to cygwin.din and increase the minor API version. Fix mbrtoc8() first (next bug).
- Run: `./run strfuncs/c8.c`
- Printed:

		BUG: mbrtoc8 is not exported / BUG: c8rtomb is not exported

## mbrtoc8() returns the second byte of a 3- or 4-byte character forever

- Line 395, medium, ran on Windows with a changed DLL.
- Problem: The number of bytes still to be returned is decremented only in a local variable, not in the state, so every further call returns -3 and the same byte. With a null pc8, that even happens for 2-byte characters. Also, `len > 0` is true for -1 and -2, so an uninitialized character overwrites the state after an incomplete sequence; a null character isn't stored; and a null s returns 1 instead of 0.
- Example: mbrtoc8 (&c, "\xe2\x82\xac", 3, &st), then again and again: 0xe2, 0x82, 0x82, 0x82 ... with the result -3. Expected, and on Linux: 0xe2, 0x82, 0xac, then the next character. Nobody can call it yet, as it isn't exported.
- Fix: Decrement the count in `ps->__count` with each byte returned, also if pc8 is null. Only go on if len is neither -1 nor -2, also for len 0, and treat a null s like the string "". I tried all but the last, and it worked.
- Printed:

		After adding both functions to cygwin.din, c8.c printed: BUG: mbrtoc8 (&c, "x", 1) = -3, c = 0x82, expected -3, 0xac; then BUG: mbrtoc8 (&c, "x", 1) = -3, c = 0x82, expected 1, 0x78

## GB18030: mbrtowc() returns 0 if only the last byte of an emoji is missing

- Line 899, medium, ran on Windows.
- Problem: For a 4-byte character that becomes a surrogate pair, `__gb18030_mbtowc()` returns the number of new bytes minus 1 for the first half. If 3 bytes came with an earlier call, this is 0, which means a null character. fgetwc() then returns L'\0' for the character, and the second half consumes a byte of the text after it.
- Example: In zh_CN.GB18030, a file with 65533 letters, then U+1F600 and "xyz": fgetwc() returns 0, de00, 'y', 'z' after the letters, instead of d83d, de00, 'x', 'y', 'z'. This happens whenever the buffer of the stream ends after the third byte.
- Fix: Return 1 for the first half in this case, and note in the state that no byte is left for the second half. `__fgetwc()` and mbrtoc32() then must not consume a byte for that; mbrtowc() alone has no way to express it.
- Run: `./run strfuncs/gbsplit.c`
- Printed:

		BUG: at offset 65533, fgetwc returned 0 de00 79 7a, expected d83d de00 78 79 7a

## eucJP: `__eucjp_mbtowc()` reads behind the string and takes ASCII characters as second bytes

- Line 741, medium, ran on Windows.
- Problem: After a lead byte 0x8f, it copies the next two bytes without looking at the first of them, so it reads behind the end of a string that ends with 0x8f. It also accepts second and third bytes below 0x80, because code page 20932 uses them for JIS X 0212 characters. In eucJP they are invalid, so an ASCII character gets swallowed.
- Example: In ja_JP.eucJP, mbrtowc (&w, "\xb0/", 2, &st) returns 2, and the '/' is gone; EUC-JP requires bytes from 0xa1 to 0xfe there, so -1 is right. mbstowcs (w, "a\x8f", 10) crashes if the string ends at the end of a mapping.
- Fix: Check each byte after the lead byte before reading the next one, and fail with EILSEQ if it isn't in [a1-fe]. The fork's fix for GB18030 (25f16fd88f23) does the same for reading.
- Run: `./run strfuncs/eucjp.c`
- Printed:

		BUG: mbrtowc (&w, "\xb0/", 2, &st) = 2, expected -1 / BUG: status after mbstowcs (w, "a\x8f", 10) at the end of a mapping = 11, expected 0

## strlwr() and strupr() fail for long strings, crash for very long ones, and can cut strings

- Line 1402, medium, ran on Windows.
- Problem: They convert the string to UTF-16 in an alloca() buffer and put its length into the 16-bit fields of a UNICODE_STRING. So most of a string with 32767 or more characters stays unchanged, and about 2 million overflow the stack. Converting back uses the rules for file names, so U+F02A becomes `'*'`, and if a changed letter needs more bytes than before, the end of the string gets lost.
- Example: strlwr() of 32767 letters 'A' changes none of them, and with 2000000 letters it crashes. strupr ("\xff" "abc") in ISO-8859-1 returns "\x18\xc5\xb8" "A", expected "\xff" "ABC".
- Fix: Convert the string in place, one character at a time, with mbrtowc(), RtlDowncaseUnicodeChar() or RtlUpcaseUnicodeChar(), and wcrtomb(), and leave a character alone if the result has another length. No buffer is needed then.
- Run: `./run strfuncs/strlwr.c`
- Printed:

		BUG: strlwr() of 32767 letters changed 0 of them, expected all / BUG: strlwr() of 2000000 letters: status 0xb, expected 0

## `_sys_wcstombs()` doesn't terminate the result if nothing was converted

- Line 1043, low, ran on Windows.
- Problem: The comment promises that the result always ends with a null byte, but it is only written if n > 0. So with a source length of 0, the buffer keeps its old content. `_sys_mbstowcs()` has the same condition (line 1233), e.g. for sethostname ("", 0), which then uses uninitialized memory of the stack as the name; I only read that.
- Example: A registry value of type REG_SZ with 0 bytes of data: reading it below /proc/registry returns one byte of old memory, e.g. 'f'. Expected is a null byte, as at the end of other strings.
- Fix: Write the terminator whenever there is a buffer with a known length above 0: `if (dst && len && len != (size_t) -1)`, and `if (dst && dlen)` in `_sys_mbstowcs()`. A DLL with both changes passes the program.
- Run: `./run strfuncs/regempty.c`
- Printed:

		BUG: read() returned 1, first byte 0x66, expected 1, 0

## GB18030: after a lone high surrogate, wctomb() fails forever

- Line 613, low, ran on Windows.
- Problem: `__gb18030_wctomb()` remembers a high surrogate in the state, and keeps it if the next character isn't a low surrogate. wcrtomb() resets the state after an error, but wctomb() doesn't, and wctomb (NULL, 0) doesn't reset it either. So every later call fails.
- Example: In zh_CN.GB18030: wctomb (b, 0xd83d), then wctomb (b, L'a') returns -1 each time, also after wctomb (NULL, 0). Expected at the latest after that: 1.
- Fix: Set `state->__count` = 0 at `ilseq:` and if s is NULL.
- Run: `./run strfuncs/gbwctomb.c`
- Printed:

		BUG: wctomb (b, L'a') = -1, expected 1

## mbrtoc16() stores an uninitialized value if the input is incomplete or s is NULL

- Line 347, low, ran on Windows.
- Problem: After the conversion, it always copies the local variable wc to `*pwc` and checks whether it is a surrogate. If the conversion returned -2, or s is NULL, nothing was stored in wc. So `*pwc` gets garbage, and if that happens to look like a high surrogate, the call fails with EILSEQ.
- Example: c = 0x5555; mbrtoc16 (&c, "\xe2\x82", 2, &st) returns -2, but c is 0 then. On Linux, c stays 0x5555. The same happens with mbrtoc16 (&c, NULL, 0, &st).
- Fix: Return right after the conversion if it returned -2 or if s is NULL, before wc is used.
- Run: `./run strfuncs/garbage16.c`
- Printed:

		BUG: mbrtoc16 (&c, "\xe2\x82", 2, &st) = -2, c = 0, expected -2, 0x5555

## c32rtomb() and c16rtomb() turn lone surrogates into invalid UTF-8 instead of failing

- Line 146, low, ran on Windows.
- Problem: c32rtomb() passes all values up to 0xffff to wcrtomb(), which treats 0xd800 to 0xdfff as halves of a UTF-16 pair. So c32rtomb() of a high surrogate returns 0 and writes nothing, and the next call writes 3 bytes too many. c16rtomb() does the same with a high surrogate without a low one, and mbrtoc32() accepts encoded low surrogates.
- Example: c32rtomb (b, 0xd800, &st) returns 0, and the next c32rtomb (b, 'a', &st) returns 4. On Linux, the first call returns -1 with EILSEQ. mbrtoc32 (&c, "\xed\xb0\x80", 3, &st) returns 3, on Linux -1.
- Fix: Fail with EILSEQ in c32rtomb() for 0xd800 to 0xdfff, in c16rtomb() if a high surrogate isn't followed by a low one or a low one comes alone, and in mbrtoc32() if the result is a low surrogate.
- Run: `./run strfuncs/c32surr.c`
- Printed:

		BUG: c32rtomb (b, 0xd800, &st) = 0, expected -1

## What else was checked

I read the whole file, its callers and newlib's conversion functions, and ran tests for all suspicions that a program can trigger; a DLL with trial fixes passed for the loop, the overflow, fnmatch(), the surrogates, the `\"C\"` locale, the missing terminator and most of mbrtoc8(). These turned out to be fine: the tables for SJIS, GBK, eucKR and Big5, converting every Unicode character there and back in all 7 multibyte charsets, the fork's new GB18030 loop, and the case conversion tables. strlwr() also writes one wchar_t behind its buffer, but in this build that only hits a field that is set right after it, so I don't count it. I couldn't compare eucJP with glibc, because its locale isn't installed here, and I didn't run sethostname (`\"\"`, 0), because it would rename the shared VM.
