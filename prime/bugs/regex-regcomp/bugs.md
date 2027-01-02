# Bugs found in winsup/cygwin/regex/regcomp.c

[README.md](../README.md) explains this.

## regcomp(): brackets such as [éa], [а-я ] and [^é] lose characters or their ^

- Line 1611, high, ran on Windows.
- Problem: singleton() is meant to find sets with exactly one character, so that p_bracket() can store that character instead of the set. If exactly one ASCII character is in the set, it returns that one and ignores the non-ASCII characters, ranges and classes; if the set has one non-ASCII character, it returns that one without looking at the ^. Cygwin 3.4 had this right; commit 24f34edc2a5d, which imported FreeBSD's version, lost the fix.
- Example: In en_US.UTF-8, with REG_EXTENDED: [éa] doesn't match "é"; [а-я ]+ matches only the space in "привет мир"; [^é] matches only "é", and not "x". In C.UTF-8, [^\x01-\x7f] doesn't find the é in "abcé". Bash's [[ éa =~ ^[aé]+$ ]] is false, too.
- Fix: Let singleton() return OUT if the set is inverted, or has ranges, classes, icase or more than one wide character. Return the ASCII character only if nwides is 0, and the wide one only if there is no ASCII character. FreeBSD's main has such a version.
- Run: `./run regex-regcomp/singleton.c`
- Printed:

		BUG en_US.UTF-8 /[^é]/ on "é": match 0-2, expected no match

## regcomp() with REG_ICASE frees memory twice for letters like the Turkish ı

- Line 1060, high, ran on Windows.
- Problem: p_bracket() calls ordinary() and then freeset(cs). For a letter whose other case is ASCII (ı, ſ, the Kelvin sign), ordinary() adds another set, reallocarray() may move the array of sets, and cs then points into freed memory. freeset() frees cs->wides through it, and regfree() frees the same pointer again, so the heap gets corrupted or the process aborts.
- Example: regcomp (&r, "ışık", REG_EXTENDED | REG_ICASE) and regfree() in en_US.UTF-8, 20 times: the process dies with SIGABRT, and with "kapı açık" on a fragmented heap also with SIGSEGV. Expected: no crash.
- Fix: Call freeset(p, cs) before ordinary(p, ch), since ch is already a copy. If singleton() returns OUT for sets with icase, as in FreeBSD's main, this can't happen either.
- Run: `./run regex-regcomp/icase.c`
- Printed:

		BUG regcomp ("ışık", REG_ICASE) and regfree, 20 times: killed by signal 6, expected exit status 0

## regcomp() without REG_EXTENDED rejects many non-ASCII letters, such as č, ą and Привет

- Line 840, high, ran on Windows.
- Problem: p_simp_re() reads the next byte as a signed char, so a byte >= 0x80 is negative and looks as if a backslash came before it. may_escape() then calls isalpha() with the whole Unicode value, which reads far behind the 256-byte table. Whatever is there decides whether regcomp() fails with REG_EESCAPE; in ISO-8859-1 locales, every accented letter fails.
- Example: regcomp (&r, "č", 0) in en_US.UTF-8 returns REG_EESCAPE ("trailing backslash"), expected 0. About 9500 of the characters up to U+FFFF fail, among them capital Cyrillic and much of Greek, Hebrew, Arabic and Thai. With REG_EXTENDED, the same happens if a backslash is before the character.
- Fix: Cast both GETNEXT() in p_simp_re() (lines 840 and 843) to uch, as FreeBSD's main does. In may_escape(), only call isalpha() for values below 0x80.
- Run: `./run regex-regcomp/escape.c`
- Printed:

		BUG en_US.UTF-8 /Привет/ on "Привет": regcomp fails: trailing backslash (\), expected match 0-12

## regexec() reports the match one character too late for basic regexes starting with `x\?`

- Line 964, high, ran on Windows.
- Problem: p_simp_re() translates `\?` to `OQUEST_/O_QUEST`. Everywhere else, the file emits (y|) instead, "until subtle bug gets fixed": with `OQUEST_`, the state after the optional character is one that a fresh start has, too. The matcher then thinks that no match can start before that point.
- Example: regcomp (&r, `"-\\?[0-9]\\+"`, 0) on "x = -5" matches at 5-6 ("5"), expected 4-6 ("-5"). `"a\\?b"` on "ab" matches at 1-2, expected 0-2. The same with `-\{0,1\}` or REG_EXTENDED and -? is right.
- Fix: Emit the same six operations for `\?` in p_simp_re() as p_ere_exp() does for '?' (lines 589-594). (Tried.)
- Run: `./run regex-regcomp/question.c`
- Printed:

		BUG en_US.UTF-8 /-\?[0-9]\+/ on "x = -5": match 5-6, expected match 4-6

## \w in regcomp() doesn't match an underscore, and \W does

- Line 1182, high, ran on Windows.
- Problem: p_b_pseudoclass() makes \w the class alnum. In glibc, \w is alnum and the underscore, which is also what this library itself takes as a word character for `\<` and \b.
- Example: regcomp (&r, `"\\w+"`, REG_EXTENDED) on "foo_bar" matches 0-3, expected 0-7. Bash's [[ foo_bar =~ $re ]] with re='^\w+$' is false, and true on Linux.
- Fix: Add CHadd(p, cs, '_') after p_b_cclass_named(p, cs, "alnum"), as FreeBSD's main does.
- Run: `./run regex-regcomp/word.c`
- Printed:

		BUG en_US.UTF-8 /\w+/ on "foo_bar": match 0-3, expected match 0-7

## In locales such as KOI8-R or ISO-8859-15, regexes with non-ASCII characters never match

- Line 1544, medium, ran on Windows.
- Problem: With a single-byte charset, wgetnext() converts the characters of the regex to Unicode, and CHaddtype() fills classes by Unicode value. But regexec() uses xmbrtowc_dummy() if MB_CUR_MAX is 1, which yields the raw bytes of the string, so only ISO-8859-1 works. In the C locale, classes contain the Latin-1 letters for the same reason.
- Example: In ru_RU.KOI8-R, none of the 128 characters above 0x7f matches itself as a regex; in ISO-8859-15 and CP1252, the euro sign doesn't. In the C locale, which a program has without setlocale(), [[:alpha:]] matches the first byte of a UTF-8 "é"; on Linux, it doesn't.
- Fix: Use the multibyte matcher, NC = 128 and code point ranges for every charset except ASCII, by replacing the tests of MB_CUR_MAX in regexec() (regexec.c), NC (utils.h) and p_b_term(). This was tried in a changed DLL. For ASCII, CHaddtype() must also skip values >= 0x80.
- Also in: regex/regexec.c
- Run: `./run regex-regcomp/charset.c`
- Printed:

		BUG de_DE.ISO-8859-15 /\xa4/ on "\xa4": no match, expected match 0-1 (the program prints the raw byte)

## regcomp() rejects empty alternatives like (foo|), the empty regex, and a{0}

- Line 797, medium, ran on Windows.
- Problem: p_re() and p_branch_empty() return REG_EMPTY for every empty branch. Until version 3.4, Cygwin accepted these with REG_EXTENDED on purpose, because glibc does ("undefined behaviour according to POSIX; allowed by glibc"); commit 24f34edc2a5d lost that. The test also hits a{0} and `a\{0\}`, which are valid in POSIX, because they emit no code.
- Example: regcomp (&r, "^(foo|)$", REG_EXTENDED) returns REG_EMPTY, expected 0 and a match of "foo". Bash's [[ foo =~ ^(foo|)$ ]] has status 2, expected 0. regcomp (&r, "a{0}", REG_EXTENDED) also fails.
- Fix: If p->gnuext is set, let p_branch_empty() return true without an error, and let p_branch_eat_delim() eat only one | at a time. This was tried in a changed DLL, and short regexes then agree with glibc.
- Run: `./run regex-regcomp/empty.c`
- Printed:

		BUG en_US.UTF-8 /^(foo|)$/ on "foo": regcomp fails: empty (sub)expression, expected match 0-3

## regcomp(): collation decides if a range is valid, but code points decide what matches

- Line 1148, medium, ran on Windows.
- Problem: With a multibyte charset, p_b_term() checks a range with wcscoll(), but CHaddrange() stores it as a range of code points. So in every locale except C and POSIX, ranges fail whose ends the collating order of Windows swaps, and ranges whose code points are the wrong way round are accepted but are empty.
- Example: In en_US.UTF-8, [+-.], [+-/] and [<-[] fail with REG_ERANGE; on Linux, and in C.UTF-8, they work. [a-Z] and [а-Я] are accepted but match nothing, while on Linux they match "b" and "б".
- Fix: Check start <= finish in the multibyte case, as FreeBSD does and as the file did before commit 59241913330c; then [a-Z] fails instead of matching nothing. To be like glibc instead, CHIN1() in regex2.h would have to compare by collation.
- Run: `./run regex-regcomp/range.c`
- Printed:

		BUG en_US.UTF-8 /[+-.]/ on ",": regcomp fails: invalid character range, expected match 0-1

## REG_ICASE: [^а-я] and [^[:upper:]] match non-ASCII letters that they exclude

- Line 1040, medium, ran on Windows.
- Problem: The cause is CHIN() in regex2.h. For a non-ASCII character and REG_ICASE, it tests the character, its lower case and its upper case, and combines the results with ||. For an inverted set that is wrong, because one case outside the range is enough to match; it must be &&, which Cygwin 3.4 had.
- Example: regcomp (&r, "[^а-я]", REG_EXTENDED | REG_ICASE) in en_US.UTF-8 matches "б" and "Б", expected no match. [^[:upper:]] with REG_ICASE matches "é", although it doesn't match "a".
- Fix: In CHIN() in regex2.h, combine the three CHIN1() results with && if cs->invert is set, as before commit 24f34edc2a5d.
- Also in: regex/regex2.h
- Run: `./run regex-regcomp/inverted.c`
- Printed:

		BUG en_US.UTF-8 /[^а-я]/i on "б": match 0-2, expected no match

## regcomp() rejects a backslash before an ordinary letter, such as \d or \n

- Line 1314, medium, ran on Windows.
- Problem: may_escape() refuses every letter that has no special meaning after a backslash, so regcomp() returns REG_EESCAPE. glibc takes the letter as an ordinary character, Cygwin 3.4 did so, and regex.3 and regex.7 in the same directory still say so. FreeBSD kept a compatible symbol for old programs, but Cygwin doesn't compile that, so existing programs get the error, too.
- Example: regcomp (&r, `"\\d"`, REG_EXTENDED) returns REG_EESCAPE, expected 0 and a match of "d". Bash's [[ foo_bar =~ $re ]] with re='\d' has status 2, expected 1.
- Fix: Let regcomp() pass PFLAG_LEGACY_ESC on Cygwin, so that may_escape() always returns true. This also removes the wrong isalpha() call.
- Run: `./run regex-regcomp/backslash.c`
- Printed:

		BUG en_US.UTF-8 /\d/ on "d": regcomp fails: trailing backslash (\), expected match 0-1

## regexec() hangs, or regcomp() fails, for \1 after a group repeated {0} times

- Line 1472, medium, ran on Windows.
- Problem: For {0}, repeat() drops the code of the operand, but pbegin[] and pend[] still point to the dropped group. A later \1 makes dupl() copy whatever is at these places now, e.g. half of an alternative. regcomp() then returns REG_ASSERT ("can't happen -- you found a bug"), or step() in engine.c loops forever, and not even SIGKILL ends the process.
- Example: regcomp (&r, `"(a){0}a?\\1"`, REG_EXTENDED) and regexec() on "a" never returns, expected REG_NOMATCH as on Linux. `"(a){0}x+\\1"` makes regcomp() fail with REG_ASSERT.
- Fix: In the REP(0, 0) case, mark the groups in the dropped operand as gone, and don't call dupl() for a back reference to one of them. Until the bugs of engine.c are fixed, regexec() can still report a wrong match for these.
- Run: `./run regex-regcomp/zero.c`
- Printed:

		BUG /(a){0}a?\1/ on "a": regexec() hasn't returned after 4 seconds, expected no match

## What else was checked

I read all of regcomp.c, compared it with FreeBSD's main and with Cygwin 3.4's version, compared its results with glibc for a table of regexes, for all short ones and for random ones, and ran it under AddressSanitizer on Linux. The computation of the mandatory string (findmust and the Boyer-Moore tables), leaks and the repetition code for counts above 0 turned out to be fine, and I left out what regex.3 or regex.7 document (limit of 255, `a**`, unmatched parenthesis, [--@], REG_ILLSEQ) and missing features ({,3}, [[=e=]]). The random tests also hit bugs in engine.c, which belong to its agent: after a back reference fails, matcher() can run past the end of the string `(/((a*)b)*\\2/` on `\"c\"` matched at 31-32 on Linux), and `\\B` in backref() reads the byte before the string. I tried most of the fixes in a changed DLL, where the programs then printed ok, except for the C locale in charset.c, [a-Z] and [а-Я] in range.c, and zero.c, where the engine.c bug remains; the original DLL is back in place.
