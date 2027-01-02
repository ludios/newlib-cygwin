# Bugs found in winsup/cygwin/regex/engine.c

[README.md](../README.md) explains this.

## regexec() crashes, hangs or matches behind the string with `\>`, \b or \B after é

- Line 879, high, ran on Windows.
- Problem: When walk() starts in the middle of a string, it takes the last byte of the previous character instead of decoding it, so after a multibyte letter it sees no word character. The first search decodes the letter properly, so the later steps, which find the start of the match and the groups, can't repeat that match. As asserts are off, dissect() then reads through a NULL pointer or loops forever, and matcher() goes on behind the terminating NUL.
- Example: In en_US.UTF-8, regexec() of `/(.+)\>/` on "café" with nmatch 2: SIGSEGV, expected 0-5 and 0-5. `/\(.*\)\>/` on "Übergrößé" never returns, and SIGKILL doesn't end the process. `/\>[,.]/` on "olé, x" (7 bytes) returns 11-12, expected 4-5. In bash, `re='(.+)\>'`; [[ café =~ $re ]] crashes the shell.
- Fix: If MB_CUR_MAX > 1, go back one character with stepback() and decode it with XMBRTOWC() to get c, instead of reading `*(start` - 1). In a Linux build of this code, that gave the right results.
- Run: `./run regex-engine/prevchar.c`
- Printed:

		BUG /(.+)\>/ on "café": killed by signal 11, expected 0-5 0-5

## Alternatives, ? and {m,n} don't work in a regex with a back reference

- Line 793, high, ran on Windows.
- Problem: For each alternative, backref() calls itself with esub, the end of that alternative, as the end of the regex, but with the unchanged end of the string. So an alternative only succeeds if it matches all the rest of the string, and then the rest of the regex is never checked. In an extended regex, x? and x{0,1} are compiled as alternatives, too, so matches are missed, wrong ones are found, and a group can get rm_so 0 with rm_eo -1.
- Example: regexec() of /(a|b)c\1/ on "aca": REG_NOMATCH, expected 0-3. /^(['"]?)foo\1$/ matches neither "foo" nor "'foo'", expected both. `/^(-*)(foo|bar)\1$/` matches "--foo", expected no match. /(.?)\1/ on "aa" gives group 1 as 0 to -1, expected 0-1.
- Fix: Pass stopst instead of esub in that call, and skip O_CH in the first switch of backref(), as O_QUEST is. With this, random tests in a Linux build showed no more wrong matches.
- Also in: newlib/libc/posix/engine.c
- Run: `./run regex-engine/altback.c`
- Printed:

		BUG /(a|b)c\1/ on "aca": no match, expected 0-3 0-1

## regexec() reads on behind the string if a back reference's group didn't take part

- Line 381, medium, ran on Windows.
- Problem: If the regex without its back references matches the empty string at the end, but backref() then refuses that, matcher() sets start one byte behind the terminating NUL and searches on. Only an assert() checks for that, and asserts are off. It then finds matches in whatever memory follows, or crashes where the memory ends.
- Example: regexec() of `/((a*)b)*\2/` on "c", followed in memory by "xxab": returns 0 with the match 5-6 in a string of 1 byte, expected no match behind the end. `/(([a-z]*),)*\2$/` on "foo": SIGSEGV.
- Fix: At "recycle starting later", if m->coldp == stop, free everything and return REG_NOMATCH.
- Run: `./run regex-engine/pastend.c`
- Printed:

		BUG /((a*)b)*\2/ on "c" (1 bytes): match 5-6, expected no match behind the end

## regexec() overflows the stack with a star in a star and a back reference

- Line 782, medium, ran on Windows.
- Problem: backref() remembers in m->lastpos[lev] where the last repetition ended, to notice one that matched nothing. It doesn't restore the old value when it gives up an attempt and goes back. Then an empty repetition at an earlier position looks like progress, and backref() calls itself forever, until the stack is full and the process crashes.
- Example: regexec() of `/((a)*)*\2/` on "ba", or of `/^(([a-z]+)*,*)*;\2$/` on "foo,bar;baz": the process crashes, expected REG_NOMATCH. In bash, `re='((a)*)*\2'`; [[ ba =~ $re ]] crashes, too.
- Fix: In the cases O_PLUS and `OPLUS_`, save the old m->lastpos[] entry, and put it back if the nested backref() returns NULL.
- Run: `./run regex-engine/nested.c`
- Printed:

		BUG /((a)*)*\2/ on "ba": crashed, exit status 127, expected no match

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
