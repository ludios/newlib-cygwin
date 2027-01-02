# Bugs found in winsup/cygwin/glob_pattern_p.cc

[README.md](../README.md) explains this.

## glob_pattern_p() ignores backslash quoting, so its second argument has no effect

- Line 22, medium, ran on Windows.
- Problem: When the loop finds a backslash, it advances by only one character, to the quoted character itself. The next strpbrk() then finds that character and the function returns 1. So with QUOTE nonzero, escaped `*`, `?`, `[` and `]` still count as metacharacters, and the result is always the same as with QUOTE 0.
- Example: glob_pattern_p (`"a\\*b"`, 1), i.e. the pattern `a\*b`, returns 1. It should return 0, as glibc does and as the comment at the top of the file promises ("Metacharacters can be quoted with backslashes if QUOTE is nonzero").
- Fix: After a backslash, also skip the character behind it, unless that is the terminating NUL: `if (*++pattern) pattern++;`.
- Run: `./run glob_pattern_p/quoted.c`
- Printed:

		BUG glob_pattern_p ("a\*b", 1) returned 1, expected 0

## glob_pattern_p() treats a single unmatched '[' or ']' as a pattern

- Line 17, low, ran on Windows.
- Problem: Any `[` or `]` makes the function return 1. In glibc, brackets only count if a `[` is followed later by a `]`. Cygwin's own glob() also takes an unmatched bracket as an ordinary character, so the two functions disagree about names such as `a[1`.
- Example: glob_pattern_p ("a[1", 0), glob_pattern_p ("a]1", 0) and glob_pattern_p ("a]1[", 0) return 1. They should return 0, as with glibc; the second argument makes no difference.
- Fix: At an unquoted `[`, only set a flag and go on with the next character; at a `]`, return 1 only if the flag is set. Together with the fix for quoting, this gave the same results as glibc for all strings of up to 7 characters from `a\?*[]`.
- Run: `./run glob_pattern_p/bracket.c`
- Printed:

		BUG glob_pattern_p ("a[1", 0) returned 1, expected 0; glob() matches only the file of that name: yes

## What else was checked

I checked the whole file (one function), newlib's strpbrk(), the declaration in glob.h and Cygwin's glob(), and compared a copy of the code with glibc's function for all strings of up to 7 characters from `a\?*[]`. That showed two kinds of wrong results, both always 1 where glibc returns 0; it never misses a real pattern. A trailing backslash is handled correctly, and searching byte by byte in multibyte charsets is what glibc does, too. Of the programs and libraries in the test Cygwin's /bin, only cygpopt-0.dll seems to import the function (from a search for the name, not its import table), and I did not look at how it calls it.
