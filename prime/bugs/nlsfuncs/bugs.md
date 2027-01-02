# Bugs found in winsup/cygwin/nlsfuncs.cc

[README.md](../README.md) explains this.

## strcoll() and strxfrm() set errno to EILSEQ for invalid bytes, so sort gives up

- Line 293, high, ran on Windows.
- Problem: lc_mbstowcs() replaces invalid bytes by blanks, but the mbtowc function that it calls has set errno to EILSEQ by then, and strcoll_l() and strxfrm_l() leave it set although they succeed. A caller can only detect an error of strcoll() through errno, so GNU sort and ls treat this as a failure. One Latin-1 byte in a file is enough, in any UTF-8 locale.
- Example: printf 'Kuchen\nK\xe4se\nBrot\n' | LC_ALL=en_US.UTF-8 sort prints nothing but "sort: string comparison failed: Invalid or incomplete multibyte or wide character" and exits with status 2. On Linux it prints the 3 lines. ls prints "cannot compare file names" for such names.
- Fix: Save and restore errno in lc_mbstowcs(), e.g. with save_errno. strcoll_l() and strxfrm_l() then only set it if the Windows function fails.
- Run: `./run nlsfuncs/errno.c; ./run nlsfuncs/sort.sh`
- Printed:

		BUG errno after strcoll(): Invalid or incomplete multibyte or wide character, after strxfrm(): Invalid or incomplete multibyte or wide character, expected Success twice (sort.sh: BUG sort printed 0 lines, expected 3)

## Programs without setlocale() can't use non-ASCII directories if LANG names another charset than UTF-8

- Line 1770, medium, ran on Windows. The list has it at winsup/cygwin/strfuncs.cc:965, because [that file](../strfuncs/bugs.md) has the same bug.
- Problem: internal_setlocale() converts the working directory's POSIX path and $PATH to the charset of the environment. But since d16a56306d63 (2016), sys_mbstowcs() and sys_wcstombs() use the program's current locale, which is "C", i.e. UTF-8, until it calls setlocale(). So relative paths, getcwd() and searches in $PATH fail if the directory has a non-ASCII name, and readdir() returns UTF-8 names, although setup-locale.xml says that the charset of the environment is used.
- Example: With LC_ALL=de_DE.ISO-8859-1, in a directory named with an a-umlaut, a program that never calls setlocale(): stat ("."), access ("file") and chdir (getcwd ()) fail with ENOENT, and execlp() doesn't find a program through such a directory in $PATH. Expected: success, as after setlocale (LC_ALL, "").
- Fix: Let sys_mbstowcs() (local_includes/wchar.h) and `_sys_wcstombs()` (strfuncs.cc) use the charset in cygheap->locale again, as before d16a56306d63. That needs a wctomb member next to mbtowc, which internal_setlocale() sets.
- Run: `./run nlsfuncs/cwd.c`
- Printed:

		BUG stat("."): No such file or directory; access("file"): No such file or directory; chdir(getcwd()): No such file or directory; expected: all Success

## All output of Windows programs in a pty is lost with LANG=cy_GB, ka_GE, kk_KZ or CP1125

- Line 1666, medium, ran on Windows.
- Problem: `__eval_codepage_from_internal_charset()` returns code pages that Windows 11 doesn't have: 28600, 28604, 28606, 101, 102, 103 and 1125. The pty stores such a number in term_code_page, and convert_mb_str() gets nothing back from Windows for any character. ISO-8859-14, GEORGIAN-PS, PT154 and KOI8-T are the default charsets of cy_GB, ka_GE, kk_KZ and tg_TJ.
- Example: LC_ALL=cy_GB script -qc "cmd.exe /c echo hello" /dev/null prints nothing, with and without a pseudo console. With cy_GB.UTF-8 it prints hello.
- Fix: Return CP_UTF8 at the end of `__eval_codepage_from_internal_charset()` if IsValidCodePage() refuses the code page, so that at least ASCII gets through.
- Run: `T=60 ./run nlsfuncs/winout.sh`
- Printed:

		BUG cy_GB: cmd.exe /c echo hello printed nothing, expected hello

## strcoll() reads past the end of a string that ends in the middle of a character

- Line 297, medium, ran on Windows.
- Problem: If a conversion fails, lc_mbstowcs() skips one byte without checking whether that is the terminating NUL. After 3 of the 4 bytes of an emoji, the failing byte is the NUL, so it goes on with whatever follows in memory. In EUCJP, a final 0x8f byte makes the mbtowc function read one byte past the NUL, because lc_mbstowcs() always claims that 6 bytes are there.
- Example: strcoll ("x\xf0\x9f\x98", "x\xf0\x9f\x98") in en_US.UTF-8 with different bytes after the two NULs returns -1, not 0. If the string ends at the end of the last mapped page, the program crashes. strxfrm() does the same.
- Fix: Pass strnlen (t, 5) + 1 instead of 6 to f_mbtowc, and if the conversion fails and `*t` is 0, only reset the state and try again, without advancing t.
- Run: `./run nlsfuncs/overread.c`
- Printed:

		BUG strcoll() of two equal strings: -1, expected 0; at the end of a page: Segmentation fault, expected no signal

## strcoll() returns 0 for different strings, so sort -u drops lines

- Line 1237, medium, ran on Windows.
- Problem: strcoll_l() and wcscoll_l() return what CompareStringEx() says, and for Windows, "ß" equals "ss", "æ" equals "ae", a ligature its letters, a composed character the decomposed one, and a soft hyphen is nothing. strxfrm() returns equal keys for them, too. glibc returns a value other than 0 for all of these.
- Example: printf 'Strasse\nStraße\n' | LC_ALL=de_DE.UTF-8 sort -u prints only Strasse. On Linux it prints both lines. en_US.UTF-8 has the same problem.
- Fix: If CompareStringEx() returns CSTR_EQUAL, return the result of strcmp() or wcscmp() instead. To stay consistent, strxfrm_l() and wcsxfrm_l() must append the string itself to the key.
- Run: `./run nlsfuncs/collate.c; ./run nlsfuncs/sortu.sh`
- Printed:

		BUG 4 of 4 pairs of different strings compare equal, expected 0 (sortu.sh: BUG sort -u printed 1 of the lines Strasse and Straße, expected both)

## az_AZ, bs_BA, uz_UZ, ff_SN and zh_HK get the wrong script

- Line 90, medium, ran on Windows.
- Problem: resolve_locale_proc() takes the first Windows locale with the right language and territory. In alphabetical order, that is az-Cyrl-AZ, bs-Cyrl-BA, uz-Cyrl-UZ, ff-Adlm-SN and zh-Hans-HK, and override_locale[] doesn't list these locales. With the default charsets of bs_BA (ISO-8859-2) and uz_UZ (ISO-8859-1), which have no Cyrillic letters, the names of days and months are even empty.
- Example: LC_ALL=az_AZ.UTF-8 date +%A prints a Cyrillic name on a Sunday, while Linux prints "bazar günü". LC_ALL=bs_BA date +%A prints an empty line. The currency symbol of zh_HK is "$" instead of "HK$".
- Fix: Add az-AZ, bs-BA, uz-UZ and ff-SN with their -Latn- names, and zh-HK with itself, to override_locale[], which is sorted by the first letter.
- Run: `./run nlsfuncs/script.c`
- Printed:

		BUG az_AZ.UTF-8: DAY_1 is базар, expected Latin letters: bazar

## setlocale() never returns for a locale alias whose replacement isn't supported

- Line 1728, medium, ran on Windows.
- Problem: `__set_locale_from_locale_alias()` returns the replacement from /usr/share/locale/locale.alias without checking it. If `__loadlocale()` in newlib/libc/locale/locale.c then refuses it, it jumps to "restart", where it does nothing for a replaced name and checks the same name again, forever. With such a name in LANG, each Cygwin program that gets it runs into this while it starts, because the DLL calls setlocale() itself. setup-locale.xml says that such an alias isn't accepted.
- Example: With the line "yiddish yi_US.CP1255" in locale.alias (glibc has yi_US, Windows doesn't), setlocale (LC_ALL, "yiddish") uses CPU time forever. Expected: NULL. An alias without a second word in its line does the same.
- Fix: In `__loadlocale()` in newlib/libc/locale/locale.c, return NULL after "restart" if locale is already tmp_locale.
- Also in: newlib/libc/locale/locale.c
- Run: `./run nlsfuncs/aliasloop.c`
- Printed:

		BUG setlocale (LC_ALL, "yiddish") hadn't returned after 5 seconds, expected NULL

## fnmatch() and glob(): [Cc]h doesn't match "ch" in Czech, Hungarian, Danish and others

- Line 1405, medium, ran on Windows. The list has it at winsup/cygwin/libc/fnmatch.c:263, because [that file](../libc-fnmatch/bugs.md) has the same bug.
- Problem: next_unicode_char() says that "ch" is one character in cs_CZ, like "sz" in hu_HU and "aa" in da_DK. fnmatch() and glob() then compare both letters together with each member of a bracket expression, so a single letter in brackets never matches the first one of such a pair. glibc matches it, and only treats the pair as one character for [[.ch.]].
- Example: In cs_CZ.UTF-8, fnmatch ("[Cc]hangelog", "Changelog", 0) returns FNM_NOMATCH and glob ("/tmp/[Cc]heck.c") finds nothing although /tmp/check.c exists. Both match on Linux.
- Fix: In rangematch() in libc/fnmatch.c and match() in glob.cc, compare members with the single next character, and only use more characters of the string if the member is a collating symbol with that many characters.
- Also in: libc/fnmatch.c, glob.cc
- Run: `./run nlsfuncs/bracket.c`
- Printed:

		BUG cs_CZ.UTF-8: fnmatch ("[Cc]hangelog", "Changelog") = 1, expected 0

## mn_MN uses the traditional Mongolian script instead of Cyrillic

- Line 166, medium, ran on Windows.
- Problem: override_locale[] maps mn-MN to mn-Mong-MN. The table is for locales whose script differs from that on Linux, but glibc's mn_MN is Cyrillic, and so is Windows' own mn-MN. So the entry causes the difference instead of removing it.
- Example: LC_ALL=mn_MN.UTF-8: nl_langinfo (DAY_1) returns a name in Mongolian script (U+1828...). Linux returns "Ням", and Windows' mn-MN has "ням".
- Fix: Remove the entry for mn-MN. The enumeration then finds mn-MN itself first.
- Run: `./run nlsfuncs/mongolian.c`
- Printed:

		BUG DAY_1 of mn_MN.UTF-8 is ᠨᠢᠮ᠎ᠠ (U+1828...), expected Cyrillic, as with glibc: Ням, or Windows' mn-MN: ням

## strftime ("%r") doesn't tell morning from evening in en_GB, and is empty in fa_IR

- Line 692, medium, ran on Windows.
- Problem: For locales with a 24-hour clock, `__eval_datetimefmt()` with DT_AMPM turns "HH:mm:ss" into "%I:%M:%S", without %p, as Windows' format has no AM/PM marker. For fa_IR, the format comes from lc_era, where t_fmt_ampm is empty, and unlike the other formats, it is used without checking that.
- Example: LC_ALL=en_GB.UTF-8 date +%r prints 08:00:00 at 8:00 and at 20:00. Linux prints " 8:00:00 am UTC" and " 8:00:00 pm UTC". In fa_IR.UTF-8 it prints an empty line, while Linux prints 08:00:00.
- Fix: With DT_AMPM, let `__eval_datetimefmt()` append " %p" if the format had no "t". Use era->t_fmt_ampm only if it isn't empty.
- Run: `./run nlsfuncs/ampm.c`
- Printed:

		BUG en_GB.UTF-8: %r is "08:00:00" at 8:00 and "08:00:00" at 20:00, %p is "PM", expected times that differ

## nl_langinfo() returns garbage and a freed string for digits that the charset lacks

- Line 836, low, ran on Windows.
- Problem: `__set_lc_ctype_from_win()` adds the result of f_wctomb() to the pointer without checking for -1. So the string of each digit that the charset doesn't have gets overwritten by the next wide digit. The string of the 9 then begins at the end of the buffer, so rebase_locale_buf() skips it, and it keeps pointing into the block that shrink_locale_buf() has freed.
- Example: setlocale (LC_ALL, "ar_SA") (ISO-8859-6), then nl_langinfo (`_NL_CTYPE_OUTDIGIT1_MB`) returns "b\x06" and `_NL_CTYPE_OUTDIGIT9_MB` points to freed memory. glibc returns "1" and "9". "locale -k LC_CTYPE" prints these strings.
- Fix: If f_wctomb() returns -1, store the ASCII digit '0' + i instead and advance the pointer by 1.
- Run: `./run nlsfuncs/outdigit.c`
- Printed:

		BUG digits 1 and 9 of ar_SA are "b\x06" "", expected "1" "9", as with glibc

## Three-letter languages are taken for two-letter ones: tig_ER becomes Tigrinya, sat_IN Sanskrit

- Line 77, low, ran on Windows.
- Problem: resolve_locale_proc() compares only as many letters as the language of the Windows locale has. So "ti" matches a search for "tig", and ti-ER comes before tig-ER in the enumeration. Languages that don't exist are accepted for the same reason.
- Example: LC_ALL=tig_ER.UTF-8 uses ti-ER although Windows has tig-ER, sat_IN uses sa-IN instead of sat-Olck-IN, and setlocale (LC_ALL, "enx_US.UTF-8") succeeds. Linux returns NULL for the last one.
- Fix: Also require that the searched name has a '-' after the compared letters: loc->search_iso639[iso639_end - iso639] == L'-'.
- Run: `./run nlsfuncs/prefix.c`
- Printed:

		BUG setlocale (LC_ALL, "enx_US.UTF-8") returned enx_US.UTF-8, expected NULL

## ja_JP@cjknarrow without a charset loses LC_MESSAGES and the era formats

- Line 561, low, ran on Windows.
- Problem: `__set_lc_time_from_win()` and `__set_lc_messages_from_win()` (line 1069) only remove the `@cjk*` modifiers if the name contains a charset. Without one, they search their tables for "ja_JP@cjknarrow" and find nothing. So LC_MESSAGES silently stays that of the C locale, and LC_TIME loses eras, alternative digits and the formats from glibc.
- Example: setlocale (LC_ALL, "fr_FR@cjkwide"), then nl_langinfo (YESEXPR) returns "^[yY]", so "oui" isn't accepted. With fr_FR it returns "^[+1oOyY]". In ja_JP@cjknarrow, ERA_D_FMT is empty.
- Fix: In both functions, also cut off a `@cjk*` modifier if the name has no '.', as `__set_charset_from_locale()` does.
- Run: `./run nlsfuncs/cjkmod.c`
- Printed:

		BUG YESEXPR of fr_FR@cjkwide is ^[yY], expected ^[+1oOyY], as in fr_FR

## fr_FR and de_CH have no thousands separator, and decimal_point can be empty

- Line 260, low, ran on Windows.
- Problem: lc_wcstombs() silently drops characters that the charset doesn't have. Windows separates thousands by U+202F in French and by U+2019 in Switzerland, and the default charset ISO-8859-1 has neither, so thousands_sep is empty. glibc uses a similar character instead. If the decimal point is dropped, printf() writes wrong numbers.
- Example: LC_ALL=fr_FR: printf ("%'d", 1234567) writes 1234567, while Linux writes the groups with a no-break space (\xa0) between them. LC_ALL=ps_AF.ISO-8859-6: printf ("%.1f", 1.5) writes 15.
- Fix: After converting the decimal points and thousands separators of LC_NUMERIC and LC_MONETARY, replace an empty result for a non-empty wide string: U+202F by U+00A0 or a blank, U+2019 by "'", U+066B by "." and U+066C by ",".
- Run: `./run nlsfuncs/thousands.c`
- Printed:

		BUG thousands_sep of fr_FR has 0 bytes, expected 1 (\xa0): 1234567

## currency_symbol is "EUR " with a trailing blank in de_DE and other locales

- Line 964, low, ran on Windows.
- Problem: If the charset doesn't have the currency symbol, currency_symbol points to int_curr_symbol, whose 4th character is the separator. A comment says "As on Linux", but glibc has "EUR" without the blank. This affects 65 locales with their default charset.
- Example: setlocale (LC_ALL, "de_DE"), then localeconv ()->currency_symbol is "EUR " and strfmon ("%n", 1.5) writes "1,50 EUR ". Expected, as on Linux: "EUR" and "1,50 EUR".
- Fix: Store a copy of the first 3 characters of int_curr_symbol in the buffer and let currency_symbol point to that.
- Run: `./run nlsfuncs/currency.c`
- Printed:

		BUG currency_symbol is "EUR ", expected "EUR"; strfmon ("%n") writes "1,50 EUR ", expected "1,50 EUR"

## fnmatch() doesn't match Hungarian collating symbols such as [[.dz.]] and [[.lly.]]

- Line 1416, low, ran on Windows.
- Problem: next_unicode_char() uses bsearch() with a comparison that only looks at the beginning of the string. Several entries can match, and entries of other locales in between send the search the wrong way, so it returns a shorter element or none. For 138 of the 2925 entries in the table, the length is wrong if text follows.
- Example: In hu_HU.UTF-8, fnmatch ("[[.dz.]]a", "dza", 0) and fnmatch ("[[.lly.]]", "lly", 0) return FNM_NOMATCH. Both match on Linux.
- Fix: Try the lengths from the longest element down to 2, and look up exactly that many characters with is_unicode_coll_elem()'s comparison.
- Run: `./run nlsfuncs/collelem.c`
- Printed:

		BUG hu_HU.UTF-8: fnmatch ("[[.dz.]]a", "dza") = 1, expected 0

## [[=x=]] matches characters that only begin with x when decomposed

- Line 1338, low, ran on Windows.
- Problem: is_unicode_equiv() only compares the first character of both decompositions. So all Hangul syllables with the same first consonant count as equivalent, and so do a ligature and its first letter, or a fraction and its numerator. glibc doesn't match any of them.
- Example: fnmatch ("[[=가=]]", "각", 0) in ko_KR.UTF-8, and fnmatch () of "[[=f=]]" with the ligature U+FB01 or "[[=1=]]" with U+00BD in en_US.UTF-8, return 0. Linux returns FNM_NOMATCH.
- Fix: Return 1 only if everything after the base character in both decompositions consists of combining marks (e.g. C3_NONSPACING from GetStringTypeW()), or if both decompositions are the same.
- Run: `./run nlsfuncs/equiv.c`
- Printed:

		BUG fnmatch ("[[=가=]]", "각") = 0, expected 1

## strftime ("%e %B") has the wrong case of the month in Russian, Polish, Czech and others

- Line 604, low, ran on Windows.
- Problem: MON_1 to MON_12 get the nominative from LOCALE_SMONTHNAME1 etc. Since glibc 2.27, and in POSIX.1-2024, %B is the form that belongs next to a day, which is the genitive in these languages. Windows has it, too, with the flag LOCALE_RETURN_GENITIVE_NAMES.
- Example: LC_ALL=ru_RU.UTF-8 date '+%e %B' prints " 1 Январь" on January 1. Linux prints " 1 января".
- Fix: Add LOCALE_RETURN_GENITIVE_NAMES to the type in the loop for wmonth, and fill alt_month with the nominative.
- Run: `./run nlsfuncs/genitive.c`
- Printed:

		BUG strftime ("%e %B") in pl_PL.UTF-8: " 1 styczeń", expected " 1 stycznia"

## setlocale() refuses no_NO.UTF-8 although a comment says that it works

- Line 189, low, ran on Windows.
- Problem: The comment above override_locale[] says that Linux supports no_NO, too, and that "Windows can resolve that nicely". That was true for ResolveLocaleName(). resolve_locale_name(), which replaced it in b5b67a65f87c, only finds locales that Windows lists, and no-NO isn't one of them.
- Example: setlocale (LC_ALL, "no_NO.UTF-8") returns NULL with ENOENT. Expected: success, with the data of nb_NO, because default_codeset[], made on Fedora, lists no_NO. (Upstream glibc doesn't have it.)
- Fix: Add { L"no-NO", L"nb-NO" } to override_locale[].
- Run: `./run nlsfuncs/nono.c`
- Printed:

		BUG setlocale (LC_ALL, "no_NO.UTF-8") returned NULL, expected the name, as for nb_NO.UTF-8 (nb_NO.UTF-8)

## What else was checked

I read the whole file with its tables, callers and newlib's locale.c, tried about 330 locales on Windows, and ran most of the programs on Linux with glibc 2.44 too. These suspicions were wrong or do no harm: the buffer for LC_TIME is large enough for every Windows locale, the "% 1" alignment checks do nothing but that is harmless on x86_64, wcsxfrm() and strxfrm() return the right lengths, and the inverted GetLocaleInfoEx() check in `__set_charset_from_locale()` only gives UTF-8 to locales that glibc doesn't have. I saw two bugs in other files and didn't follow them up: strfmon() (libc/strfmon.c) writes only the first byte of a multibyte separator, e.g. in fr_FR.UTF-8, and newlib's locale.c turns ISO-8859-10 into "ISO-8859-0". I haven't built or tested any of the fixes, and the one for the charset of file names (cwd.c) changes functions that the whole DLL uses, so it needs the most care.
