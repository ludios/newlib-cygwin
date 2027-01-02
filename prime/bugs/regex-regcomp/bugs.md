# Bugs found in winsup/cygwin/regex/regcomp.c

[README.md](../README.md) explains this.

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
