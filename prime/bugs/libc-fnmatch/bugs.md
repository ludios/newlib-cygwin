# Bugs found in winsup/cygwin/libc/fnmatch.c

[README.md](../README.md) explains this.

## fnmatch() goes wrong if the pattern or string isn't valid UTF-8

- Line 98, high, ran on Windows. The list has it at winsup/cygwin/strfuncs.cc:460, because [that file](../strfuncs/bugs.md) has the same bug.
- Problem: mbsnrtowci() in strfuncs.cc, which only fnmatch() uses, tests `bytes > 0` although `bytes` is a size_t, so the error values -1 and -2 count as lengths. After an invalid byte, it steps back one or two bytes, reads the same part again and again until the count runs out, and leaves uninitialized stack memory in the converted copy. So names that match don't, different strings can match, and if the invalid byte comes first, it reads before the beginning of the string.
- Example: In C.UTF-8, fnmatch (`"*.txt"`, "b\xe4r.txt", 0) returns 1 instead of 0, fnmatch ("/home/j\xf6rg", "/home/j\xe4rn", 0) returns 0 instead of 1, and fnmatch ("?r", "\xe4r", 0) crashes if the page before the string isn't accessible.
- Fix: In mbsnrtowci() in winsup/cygwin/strfuncs.cc, test for (size_t) -1 and (size_t) -2 first, so that the last branch, which copies the byte, runs for them. Tried with a changed DLL: all lines are ok then.
- Run: `./run libc-fnmatch/invalid.c`
- Printed:

		BUG: fnmatch ("/home/j\xf6rg", "/home/j\xe4rn", 0) = 0, expected 1

## fnmatch() overflows the stack with long strings, so dash crashes in case

- Line 82, medium, ran on Windows.
- Problem: Since commit c36064bbd0c5 (3.5.0), fnmatch() copies the pattern and the string to the stack with alloca(), at 4 bytes per input byte, without a limit. With the usual stack of 2 MB, a string of somewhere between 500000 and 600000 bytes kills the program. dash does its pattern matching with fnmatch(), so a script crashes if it matches a long variable.
- Example: dash -c 'x=$(head -c 600000 /dev/zero | tr "\0" a); case $x in `*b*)` ;; esac' ends with a segmentation fault, and so does fnmatch (`"*b"`, a string of 600000 bytes, 0). bash, and fnmatch() on Linux, have no problem with these.
- Fix: Use alloca() only for small sizes, e.g. up to 64 KB, and otherwise malloc() the buffer and free it before returning. (Tried.)
- Run: `./run libc-fnmatch/longstring.c; ./run libc-fnmatch/dashlong.sh`
- Printed:

		BUG: fnmatch ("*b", string of 600000 bytes, 0) in the main thread: killed by signal 11, expected 0; and from dashlong.sh: BUG: dash exits with 139, expected 0 (139: segmentation fault)

## fnmatch(): [c], [a-z] and [[:alpha:]] take "ch" as one character in Czech, Hungarian etc.

- Line 263, medium, ran on Windows.
- Problem: rangematch() asks next_unicode_char() how long the next collating element of the string is, and then treats all of it as the character to match, even if the brackets contain no [.ch.]. So [c] and [a-z] don't match the c of "ch", while [[:alpha:]] and [!x] swallow both letters. POSIX says that [ch] means c or h, and only [[.ch.]] means the pair; glibc does that, too.
- Example: In cs_CZ.UTF-8, fnmatch ("[Cc]hangelog", "Changelog", 0) and fnmatch ("[a-z]heck.c", "check.c", 0) return 1 instead of 0, and fnmatch ("[[:alpha:]]", "ch", 0) returns 0 instead of 1. The same happens with "sz" in hu_HU and "Aa" in da_DK.
- Fix: Start with a tlen of 1 instead of next_unicode_char(), compare the clen characters of each list element with the string, and set tlen to clen only if a longer [. .] element matches. The FNM_CASEFOLD loops must then fold clen and c2len characters, not tlen. (Tried.)
- Also in: glob.cc
- Run: `./run libc-fnmatch/czech.c`
- Printed:

		BUG: cs_CZ.UTF-8: fnmatch ("[Cc]hangelog", "Changelog", 0) = 1, expected 0

## fnmatch() reads past the end of a pattern that ends in a backslash

- Line 186, medium, ran on Windows.
- Problem: For a backslash at the end, fnmatch() takes the terminating 0 as the quoted character and moves the pattern pointer past it. If the string ends there, too, the 0s match, and the loop goes on with whatever is behind both arrays on the stack. rangematch() does the same in lines 301 and 321 for an open bracket such as `"[a\"`. So the result depends on garbage, while POSIX demands a nonzero value.
- Example: fnmatch (`"foo\\"`, "foo", 0) returns 0 or 1, depending on what earlier calls left on the stack; fnmatch (`"\\"`, "", 0) usually returned 0. Expected: always 1, as on Linux.
- Fix: Return FNM_NOMATCH if the character after the backslash is EOS, as FreeBSD does now, and in rangematch() return RANGE_ERROR if EOS follows the backslash. (Tried.)
- Run: `./run libc-fnmatch/backslash.c`
- Printed:

		BUG: fnmatch ("foo\", "foo", 0) = 1, or 0 or 1 with other garbage on the stack; expected 1

## fnmatch() with FNM_CASEFOLD: [[:upper:]] matches nothing, [![:upper:]] everything

- Line 277, medium, ran on Windows.
- Problem: With FNM_CASEFOLD, rangematch() first changes the character in the string to lower case, and then passes that to iswctype(). So [[:upper:]] can't match any letter, not even an upper-case one. glibc folds only for the comparison with characters and ranges, and passes the original character to iswctype().
- Example: fnmatch `("[[:upper:]]*"`, "README", FNM_CASEFOLD) returns 1 instead of 0, and fnmatch `("[![:upper:]]*"`, "README", FNM_CASEFOLD) returns 0 instead of 1.
- Fix: Don't change the string in place: fold a copy for the comparisons, and give iswctype() the original character. (Tried.)
- Run: `./run libc-fnmatch/upper.c`
- Printed:

		BUG: fnmatch ("[[:upper:]]*", "README", FNM_CASEFOLD) = 1, expected 0

## fnmatch() with FNM_PATHNAME: an unclosed [ before a slash never matches itself

- Line 299, medium, ran on Windows.
- Problem: If rangematch() meets a slash before the closing bracket, it returns RANGE_NOMATCH, so the whole match fails. POSIX says that the [ is then an ordinary character. Without FNM_PATHNAME, or without a slash behind it, an unclosed [ does match itself.
- Example: fnmatch (`"a[1/*.c"`, "a[1/b.c", FNM_PATHNAME) returns 1, expected 0, as on Linux.
- Fix: Return RANGE_ERROR instead of RANGE_NOMATCH there, which makes the [ literal, as POSIX says. (Removing the check would do what glibc does, which also accepts `"[!/]*"` for "abc"; Cygwin refuses that now.) (Tried.)
- Run: `./run libc-fnmatch/slash.c`
- Printed:

		BUG: fnmatch ("a[1/b", "a[1/b", FNM_PATHNAME) = 1, expected 0

## fnmatch() takes a quoted `\[` in brackets as the start of [: or [. or [=

- Line 302, low, ran on Windows.
- Problem: After a backslash, rangematch() skips it and then still looks for a class expression, so the quoted [ isn't literal. Line 335 does the same with the end of a range. dash shows it, too, as it matches with fnmatch().
- Example: fnmatch `("[\\[:alpha:]]"`, ":]", 0) returns 1 instead of 0, and with the string "z" 0 instead of 1. In dash, `case a] in [\[:alpha:]])` doesn't match, but does in bash.
- Fix: Only call check_classes_expr() if the character wasn't quoted, as FreeBSD does now, both for the start and for the end of a range. The change in line 302 was tried with a changed DLL.
- Run: `./run libc-fnmatch/quoted.c`
- Printed:

		BUG: fnmatch ("[\[:alpha:]]", "z", 0) = 0, expected 1

## fnmatch() in the C locale: [[=a=]] also matches A and ä

- Line 311, low, ran on Windows.
- Problem: Ranges are compared by character value in the C locale, but equivalence classes always go through is_unicode_equiv(), which ignores case and accents. In the C and POSIX locale, and in C.UTF-8, each character is only equivalent to itself.
- Example: fnmatch ("[[=a=]]", "A", 0) returns 0 in the C locale, expected 1, as on Linux. Cygwin's regexec() doesn't match there, either.
- Fix: In is_unicode_equiv() in winsup/cygwin/nlsfuncs.cc, return test == eqv if `__get_current_collate_locale` ()->win_locale[0] is 0, which also fixes glob(). The same check in fnmatch.c was tried with a changed DLL.
- Also in: glob.cc
- Run: `./run libc-fnmatch/cequiv.c`
- Printed:

		BUG: C: fnmatch ("[[=a=]]", "A", 0) = 0, expected 1

## What else was checked

I read all of fnmatch.c and its helpers, compared it with FreeBSD's current version, and compared its results with glibc's for millions of random patterns (a copy of the code on Linux, C locale) and about 130 chosen ones on Windows; the original DLL is back in place. The handling of `*` and backtracking, FNM_PERIOD, FNM_LEADING_DIR, FNM_NOESCAPE, 4-byte UTF-8 characters and programs that never call setlocale() turned out to be right; where else the two differ (e.g. `\"[a-\"`, `\"[[.\"`, or `\"*\\/\"` with FNM_PATHNAME), glibc is wrong or POSIX leaves it open. `[[.dz.]]` in hu_HU and the too generous is_unicode_equiv() also show in fnmatch(), but their causes are in nlsfuncs.cc, whose agent has them. I left out that `[![:foo:]]` with an unknown class matches everything (glibc: nothing), and that ranges of punctuation such as `[+-/]` follow Windows' order in en_US, because POSIX leaves both open.
