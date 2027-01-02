# Bugs found in winsup/cygwin/libc/strfmon.c

[README.md](../README.md) explains this.

## strfmon() adds stray blanks to conversions that follow one with a field width

- Line 144, high, ran on Windows.
- Problem: pad_size is set to 0 once before the loop, not for each conversion. When a conversion is right-justified to its width, line 387 reuses pad_size for the length of the text, and the next conversion without "#" writes that many blanks first. The output is wrong, or the call fails with E2BIG although the buffer is large enough.
- Example: In en_US.UTF-8, strfmon (b, sizeof b, "%12n|%12n", 1234.5, 2345.5) writes " $1,234.50| $2,345.50"; expected " $1,234.50| $2,345.50". strfmon (b, 20, "%12n %n", 1.5, 2.5) returns -1 with E2BIG; expected 18.
- Fix: Set pad_size = 0 next to width = -1 at the start of each conversion, as FreeBSD does now. (Tried.)
- Run: `./run libc-strfmon/width.c`
- Printed:

		BUG strfmon ("%12n|%12n", 1234.5, 2345.5) writes "   $1,234.50|         $2,345.50", expected "   $1,234.50|   $2,345.50"

## strfmon("%!n") loses the minus sign in locales such as nl_NL, de_CH and hi_IN

- Line 332, high, ran on Windows.
- Problem: If n_sign_posn is 4 (the sign follows the currency symbol), the sign is only written inside the blocks that write the currency symbol (lines 332 and 356). The "!" flag skips these blocks, so the sign is lost and a negative amount looks positive. About 80 of the 927 Windows locales have n_sign_posn 4.
- Example: In nl_NL.UTF-8, strfmon (b, sizeof b, "%!n", -12.0) writes "12,00"; Linux writes "-12,00".
- Fix: In both blocks, also write signstr if SUPRESS_CURR_SYMBOL is set and sign_posn is 4. `__calc_left_pad()` should then ignore the symbol and its blank if "!" is given, or "%!#5n" doesn't align in hi_IN. FreeBSD still has this bug.
- Run: `./run libc-strfmon/minus.c`
- Printed:

		BUG nl_NL.UTF-8 (n_sign_posn 4): strfmon ("%!n", -12.0) writes "12,00", expected something with "-"

## strfmon() writes only the first byte of multibyte separators, so the result is invalid UTF-8

- Line 552, high, ran on Windows.
- Problem: `__format_grouped_double()` keeps mon_decimal_point and mon_thousands_sep in one char each. In UTF-8, 272 of the 927 Windows locales have a thousands separator of 2 or 3 bytes (fr, ru, pl, sv, cs, de_CH ...), and only its first byte is written. Line 604 also assumes that the decimal point in asprintf()'s output has one byte, so in ps_AF, where it has two, the digits are grouped wrongly.
- Example: In fr_FR.UTF-8, strfmon (b, sizeof b, "%!n", 1234.57) writes "1\xe2" "234,57", and mbstowcs() of it fails. Linux writes "1\xe2\x80\xaf" "234,57".
- Fix: Keep both separators as strings, copy them with memcpy(), and make rslt large enough, as FreeBSD does now. In line 604, subtract strlen (localeconv ()->decimal_point) instead of 1, which FreeBSD doesn't do. (Tried.)
- Run: `./run libc-strfmon/multibyte.c`
- Printed:

		BUG fr_FR.UTF-8: strfmon ("%!(.2n", 1234.57) writes "1<e2>234,57", expected "1<e2><80><af>234,57"

## strfmon_l() formats with the current locale instead of the one it is given

- Line 446, high, ran on Windows.
- Problem: vstrfmon_l() only takes the currency symbol from its loc argument. `__setup_vars()` (line 446) and `__format_grouped_double()` (line 544) call localeconv(), so the separators, grouping, number of decimals, signs and order come from the current locale of the thread. The result is a mixture of two locales.
- Example: In the C locale, strfmon_l (b, sizeof b, newlocale (LC_ALL_MASK, "de_DE.UTF-8", 0), "%n", 1234.5) writes "€1234.50"; Linux writes "1.234,50 €".
- Fix: Pass the lc of vstrfmon_l() to `__setup_vars()`, `__calc_left_pad()` and `__format_grouped_double()`, as FreeBSD does now. asprintf() still uses the current locale, so the length of its decimal point must come from localeconv().
- Run: `./run libc-strfmon/withlocale.c`
- Printed:

		BUG in C: strfmon_l (de_DE, "%n", 1234.5) writes "<e2><82><ac>1234.50", expected "1.234,50 <e2><82><ac>"

## strfmon() crashes or writes ".nf" for infinity and NaN

- Line 578, medium, ran on Windows.
- Problem: `__format_grouped_double()` expects a decimal point and right_prec decimals in the output of asprintf(), but "inf" and "nan" have none, so it replaces a letter by the decimal point. With 3 or more decimals and no grouping, avalue_size gets negative, and line 635 calls memcpy() with a size near SIZE_MAX, which overwrites the heap until it faults. That happens with "%.3n" in the C locale, and with "%^n" in locales with 3 decimals, such as ar_KW.
- Example: strfmon (b, sizeof b, "%n", INFINITY) writes ".nf"; Linux writes "inf". strfmon (b, sizeof b, "%.3n", INFINITY) in the C locale dies with SIGSEGV; Linux writes "inf", too.
- Fix: Before the call of asprintf(), set right_prec = 0 if the value isn't finite. Tried with a changed DLL: it works. FreeBSD still has this bug.
- Run: `./run libc-strfmon/infinity.c`
- Printed:

		BUG strfmon ("%.3n", INFINITY): child got signal 11, exit status 0, expected 0, 0

## strfmon() writes negative amounts in parentheses in the C locale, without a minus sign

- Line 478, medium, ran on Windows.
- Problem: In the C locale, n_sign_posn is CHAR_MAX, which means unspecified. `__setup_vars()` replaces that by 0, which means parentheses. So every program that hasn't called setlocale() gets "(12.50)" instead of "-12.50".
- Example: Without setlocale(), strfmon (b, sizeof b, "%n", -12.5) writes "(12.50)"; Linux writes "-12.50".
- Fix: Use `*sign_posn` = 1 as the default, as FreeBSD does now.
- Run: `./run libc-strfmon/clocale.c`
- Printed:

		BUG strfmon ("%n", -12.5) writes "(12.50)", expected "-12.50"

## strfmon("%i") writes a trailing or a doubled blank

- Line 247, medium, ran on Windows.
- Problem: int_curr_symbol has four characters, e.g. "EUR ": the last one is the separator, not part of the symbol. strfmon() writes all four, and then the blank that sep_by_space asks for as well. So there is a trailing blank where the symbol follows the amount, and a second blank in many locales where it precedes the amount.
- Example: In de_DE.UTF-8, strfmon (b, sizeof b, "%i", 1.5) writes "1,50 EUR "; Linux writes "1,50 EUR". In de_CH.UTF-8, it writes "CHF 1.50"; Linux writes "CHF 1.50".
- Fix: Cut currency_symbol after three characters, as FreeBSD does now. That alone turns "USD 1.50" in en_US into "USD1.50", so also set int_p_sep_by_space and int_n_sep_by_space to 1 in winsup/cygwin/nlsfuncs.cc, as glibc's en_US does.
- Run: `./run libc-strfmon/intl.c`
- Printed:

		BUG de_DE: strfmon ("%i", 1.5) writes "1,50 EUR ", expected "1,50 EUR"

## strfmon("%#5n") doesn't align positive amounts with negative ones in parentheses

- Line 495, medium, ran on Windows.
- Problem: With "#", strfmon() has to put blanks before an amount to make up for the sign that the other polarity would have. `__calc_left_pad()` has no case for sign_posn 0, so it doesn't count the "(". This affects "%(#5n" in every locale, and plain "%#5n" in en_US, where Windows uses parentheses by default.
- Example: In en_US.UTF-8, strfmon (b, sizeof b, "%(#5n", v) writes "$ 123.45" for 123.45 and "($ 123.45)" for -123.45. Linux writes " $ 123.45" for the positive amount, as the example in POSIX does.
- Fix: In `__calc_left_pad()`, add a case 0 that counts one character if IS_NEGATIVE is set, as FreeBSD does now. (FreeBSD and POSIX's examples also have a blank after the positive amount, for the ")"; glibc doesn't.)
- Run: `./run libc-strfmon/paren.c`
- Printed:

		BUG strfmon ("%(#5n") writes "$   123.45" for 123.45 and "($   123.45)" for -123.45, expected the same column for "$"

## strfmon() puts the blank on the wrong side of the minus sign in nl_NL, hi_IN etc.

- Line 339, medium, ran on Windows.
- Problem: For the format "$ -1.1" (LOCALE_INEGCURR 12, 45 locales), Windows returns 1 for LOCALE_INEGSEPBYSPACE, and `__set_lc_monetary_from_win()` in winsup/cygwin/nlsfuncs.cc stores that as n_sep_by_space. But with n_sign_posn 4, POSIX's value 1 means a blank after the sign, and 2 means one between symbol and sign. So strfmon() writes neither what Linux writes nor what Windows does.
- Example: In nl_NL.UTF-8, strfmon (b, sizeof b, "%n", -12.5) writes "€- 12,50"; Linux (n_sep_by_space 2) and GetCurrencyFormatEx() write "€ -12,50".
- Fix: In nlsfuncs.cc, store 2 as n_sep_by_space and int_n_sep_by_space if LOCALE_INEGCURR is 12, or 13 ("1.1- $", which has the same problem by its definition).
- Run: `./run libc-strfmon/signspace.c`
- Printed:

		BUG nl_NL: strfmon ("%n", -12.5) writes "<e2><82><ac>- 12,50", expected "<e2><82><ac> -12,50"

## strfmon("%#5.0n") writes one fill character too many if digits are grouped

- Line 636, low, ran on Windows.
- Problem: The width for asprintf() includes a decimal point. If there are no decimals, the padding must be one less, but that is only done in the branch without grouping. So with grouping, every amount gets one fill character too many, also with plain "%#5n" in locales without decimals, such as ja_JP.
- Example: In en_US.UTF-8, strfmon (b, sizeof b, `"%=*!#5.0n"`, 12345.0) writes `"*12,345"` although the amount has all 5 digits; Linux writes " 12,345", with a blank for the sign and no fill character.
- Fix: Move "if (right_prec == 0) padded--;" behind the if/else, so that it applies to both branches. Tried with a changed DLL: it works. FreeBSD still has this bug.
- Run: `./run libc-strfmon/leftprec.c`
- Printed:

		BUG strfmon ("%=*!#5.0n", 12345.0) writes "*12,345", expected "12,345"

## What else was checked

I read the whole file, compared it with FreeBSD's current version, ran many formats, sizes and locales on Windows and with glibc, and listed the monetary data of all 927 Windows locales. A DLL with tentative fixes in strfmon.c cured eight of the ten bugs; the signspace.c one and the "USD1.50" side effect of the "%i" fix need the changes in nlsfuncs.cc, which I didn't try, and the original DLL is back in place. Not bugs: the bounds checks and E2BIG/EINVAL cases, huge numbers in the format, and -0.0 (same as glibc); a missing blank for sep_by_space 2 can't happen, because Windows never returns that value, and the memmove() in line 647 and the "%i" code in line 249 read a byte or two past their data, without any effect. Nothing is left unsettled.
