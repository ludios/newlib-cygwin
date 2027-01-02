# Bugs found in winsup/cygwin/regex/engine.c

[README.md](../README.md) explains this.

## regexec() with a back reference crashes on strings longer than about 12,000 characters

- Line 783, medium, ran on Windows.
- Problem: backref() calls itself once for each character that a * or + matches, without any limit. With Cygwin's stack of 2 MB, `.*` over about 13,000 characters overflows it, also in other threads, and the process crashes.
- Example: regexec() of `/^(['"]).*\1$/` on a quoted string of 20,000 characters: the process crashes, expected a match. 12,000 characters work, 13,000 don't.
- Fix: Keep the points to go back to in a list on the heap instead of recursing. The smallest change is to count the depth and return REG_ESPACE instead of crashing.
- Run: `./run regex-engine/deep.c`
- Printed:

		BUG /^(['"]).*\1$/ on a quoted string of 20000 characters: crashed, exit status 127, expected a match

## `\>` or \b directly before $ never matches at the end of the string

- Line 917, medium, ran on Windows.
- Problem: At each position, walk() first does all steps for ^ and $, then one for word boundaries, then one for \B. So a $ that comes after `\>` or \b in the regex isn't looked at anymore once the word boundary has matched. The same happens with \b before ^. The BUGS section of regex.3 only says that bugs may lurk in such combinations.
- Example: regexec() of `/foo\>$/` on "foo", or of /\bfoo\b$/ on "a foo": REG_NOMATCH, expected 0-3 and 2-5. `/foo\>(` |$)/ on "foo" fails, too.
- Fix: Repeat the steps for lines, word boundaries and \B at a position until the set of states doesn't change anymore.
- Also in: newlib/libc/posix/engine.c
- Run: `./run regex-engine/anchors.c`
- Printed:

		BUG /foo\>$/ on "foo": no match, expected 0-3

## `\<`, `\>` and \b treat Cyrillic and many other letters as no word characters

- Line 925, medium, ran on Windows.
- Problem: ISWORD() in regex2.h casts the character to unsigned char, so walk() tests only the low 8 bits of a wide character: U+043C becomes '<'. In UTF-8, backref() tests single bytes instead of characters (ISBOW, ISEOW, \b and \B). ISWORD() was right until commit 24f34edc2a5d replaced Cygwin's version with FreeBSD's; the BUGS section of regex.3 admits that word boundaries don't work properly in multibyte locales.
- Example: In en_US.UTF-8, regexec() of `/\<мир/` on "мир": REG_NOMATCH, expected 0-6. `/\<b/` on "жb" matches 2-3, expected no match. `/(.)\1\>/` on "éé": REG_NOMATCH, expected 0-4.
- Fix: In regex2.h, let ISWORD() use iswalnum((wint_t)(c)) again, but treat BADCHAR as no word character. In backref(), decode the characters before and after sp first.
- Run: `./run regex-engine/iswalnum.c`
- Printed:

		BUG /\<мир/ on "мир": no match, expected 0-6

## REG_ICASE is ignored when a back reference is compared

- Line 763, medium, ran on Windows.
- Problem: backref() compares the text of the group with the string by memcmp(), also if the regex was compiled with REG_ICASE. So a repetition that differs only in case is not found. glibc finds it.
- Example: regcomp() of `"\\<([a-z]+) \\1\\>"` with REG_EXTENDED | REG_ICASE, then regexec() on "The the cat": REG_NOMATCH, expected 0-7. /(a)\1/ on "aA" fails, too.
- Fix: With REG_ICASE, compare character by character with towlower(), and go on in the string by the number of bytes that were compared there, as the two cases can differ in length.
- Also in: newlib/libc/posix/engine.c
- Run: `./run regex-engine/icaseback.c`
- Printed:

		BUG /\<([a-z]+) \1\>/i on "The the cat": no match, expected 0-7

## regexec() returns wrong offsets for a repeated group with alternatives

- Line 522, medium, ran on Windows.
- Problem: To find the last repetition of (...)+ or `(...)*`, dissect() takes the longest match for each repetition and never tries a shorter one. If the rest can't be matched after that, it stops and reports the last repetition that it found, although the string goes on. Only an assert() checks for that, and asserts are off.
- Example: regexec() of /^(in|int|to)+$/ on "into" with nmatch 2: group 1 is 0-3 ("int"), expected 2-4 ("to"). /^(a|ab|bcd)+$/ on "abcd": group 1 is 0-2, expected 1-4.
- Fix: After each repetition, check with walk(m, sep, rest, ss, es, false) == rest that more repetitions can match what is left. If not, try a shorter match for it, as the loop above does.
- Also in: newlib/libc/posix/engine.c
- Run: `./run regex-engine/lastiter.c`
- Printed:

		BUG /^(in|int|to)+$/ on "into": 0-4 0-3, expected 0-4 2-4

## regexec() gives up after about 100 back references that match the empty string

- Line 757, low, ran on Windows.
- Problem: backref() counts the back references on its way that match the empty string, and fails once there are more than MAX_RECURSION (100) or so. This was meant to stop endless recursion, but also hits repetitions that do advance through other characters. regexec() then returns REG_NOMATCH for strings that match.
- Example: regexec() of /^( `*)(\1a)*$/` on 200 times 'a': REG_NOMATCH, expected a match, as with 100.
- Fix: Restore m->lastpos[] when going back (see the bug in line 782), which ends endless repetitions, and remove the limit.
- Run: `./run regex-engine/emptyback.c`
- Printed:

		BUG /^( *)(\1a)*$/ on 200 times 'a': no match, expected a match

## With REG_NOTEOL, `\>` and \b don't match at the end of the string

- Line 930, low, ran on Windows.
- Problem: walk() only accepts the end of the string as the end of a word if it also counts as the end of a line, which REG_NOTEOL turns off. According to regex.3, REG_NOTEOL only concerns $. With glibc, `\>` and \b still match.
- Example: regexec() of `/foo\>/` on "foo" with REG_NOTEOL: REG_NOMATCH, expected 0-3.
- Fix: Test c == OUT instead of flagch == EOL in the condition for EOW, and change ISEOW() for backref() in the same way.
- Also in: newlib/libc/posix/engine.c
- Run: `./run regex-engine/noteol.c`
- Printed:

		BUG /foo\>/ on "foo": no match, expected 0-3

## With REG_NEWLINE and a back reference, ^ doesn't match after the last newline

- Line 683, low, ran on Windows.
- Problem: In backref(), ^ only matches after a newline if the string doesn't end there (sp < m->endp). walk() has no such condition, and POSIX has none either. So adding a back reference to a regex changes what its ^ matches.
- Example: regcomp() of `"^(a)\\1\n^"` with REG_EXTENDED | REG_NEWLINE, then regexec() on "aa\n": REG_NOMATCH, expected a match. "^a\n^" on "a\n" matches.
- Fix: Remove "sp < m->endp &&" from the condition of OBOL.
- Also in: newlib/libc/posix/engine.c
- Run: `./run regex-engine/newlineend.c`
- Printed:

		BUG /^(a)\1\n^/ on "aa\n": no match, expected a match

## What else was checked

I read all of engine.c with regexec.c, regex2.h and regcomp.c, compared it with FreeBSD's current version (which has the same bugs), and ran tens of thousands of random regexes through a Linux build of this code next to glibc; with tentative fixes for most of the bugs, the differences that I looked at were glibc's own faults or known bugs of regcomp.c. These suspicions were wrong: the fast search for a fixed string and stepback() are right, `(a*)+` reporting an empty last repetition is documented in regex.3, and so is `\<` not matching with REG_NOTBOL. I left out what comes from regcomp.c, because that file has its own agent, and that `\`` and `\'` don't match with REG_NOTBOL and REG_NOTEOL, which looks deliberate. The DLL uses only winsup's copy of the engine; I checked newlib/libc/posix/engine.c with a few cases on Linux, where it has some of the same bugs.
