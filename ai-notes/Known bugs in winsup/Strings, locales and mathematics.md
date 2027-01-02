# Strings, locales and mathematics

[Known bugs in winsup](../Known%20bugs%20in%20winsup.md) explains this list.

## winsup/cygwin/strfuncs.cc

[Programs and details](../../prime/bugs/strfuncs/bugs.md)

- 1197 (high): `_sys_mbstowcs()` loops forever or returns garbage after an incomplete 4-byte UTF-8 sequence. Fix: Set got_high_surrogate = NULL before the `continue` at the end of that branch. A DLL with this change passes the program. [mbstowcsloop.c]
- 460 (high): mbsnrtowci() mishandles invalid bytes, so fnmatch() fails for names that aren't valid UTF-8. Fix: Check for (size_t) -1 and (size_t) -2 before `bytes > 0`, so that the existing code for broken input is used. A DLL with this change passes fnmatch.c and grepinc.sh. Also reported for libc/fnmatch.c:98. [fnmatch.c]
- 297 (medium): mbrtoc32() and mbrtoc16() fail if the input ends after 3 of 4 bytes. Fix: If no byte is left after the high surrogate, return -2 and keep the state. At the next call, compute the high surrogate again from the 3 bytes in the state; and return -1 if the second mbrtowc() returns -1. [split.c]
- 965 (medium): File names are converted with the program's locale, not the environment's charset as documented. Fix: Use the conversion functions in cygheap->locale again in `_sys_wcstombs()` and sys_mbstowcs(), as before d16a56306d63, which means storing wctomb there, too. Not tried. Also reported for nlsfuncs.cc:1770. Also in local_includes/wchar.h. [envcharset.c]
- 1018 (medium): `_sys_wcstombs()` loses lone high surrogates, skips the next character, and reads beyond the string. Fix: Look at the next wchar_t before converting a high surrogate. If it isn't a low surrogate or doesn't exist, write the 3 bytes of the lone one at once (after a Ctrl-X if the charset isn't UTF-8), and consume nothing else. A DLL with this change passes the program. [lonesurr.c]
- 993 (medium): Without setlocale(), readdir() returns another name than the one created, if it's invalid UTF-8. Fix: Change the condition to (MB_CUR_MAX > 1 || f_wctomb == `__utf8_wctomb)`. A DLL with this change passes the program. [clocale.c]
- 178 (medium): c8rtomb() and mbrtoc8() aren't exported, so programs that use them can't be linked. Fix: Add `c8rtomb NOSIGFE` and `mbrtoc8 NOSIGFE` to cygwin.din and increase the minor API version. Fix mbrtoc8() first (next bug). [c8.c]
- 395 (medium): mbrtoc8() returns the second byte of a 3- or 4-byte character forever. Fix: Decrement the count in `ps->__count` with each byte returned, also if pc8 is null. Only go on if len is neither -1 nor -2, also for len 0, and treat a null s like the string "". I tried all but the last, and it worked. Only shown with a changed DLL. [c8.c]
- 899 (medium): GB18030: mbrtowc() returns 0 if only the last byte of an emoji is missing. Fix: Return 1 for the first half in this case, and note in the state that no byte is left for the second half. `__fgetwc()` and mbrtoc32() then must not consume a byte for that; mbrtowc() alone has no way to express it. [gbsplit.c]
- 741 (medium): eucJP: `__eucjp_mbtowc()` reads behind the string and takes ASCII characters as second bytes. Fix: Check each byte after the lead byte before reading the next one, and fail with EILSEQ if it isn't in [a1-fe]. The fork's fix for GB18030 (25f16fd88f23) does the same for reading. [eucjp.c]
- 1402 (medium): strlwr() and strupr() fail for long strings, crash for very long ones, and can cut strings. Fix: Convert the string in place, one character at a time, with mbrtowc(), RtlDowncaseUnicodeChar() or RtlUpcaseUnicodeChar(), and wcrtomb(), and leave a character alone if the result has another length. No buffer is needed then. [strlwr.c]
- 1043 (low): `_sys_wcstombs()` doesn't terminate the result if nothing was converted. Fix: Write the terminator whenever there is a buffer with a known length above 0: `if (dst && len && len != (size_t) -1)`, and `if (dst && dlen)` in `_sys_mbstowcs()`. A DLL with both changes passes the program. [regempty.c]
- 613 (low): GB18030: after a lone high surrogate, wctomb() fails forever. Fix: Set `state->__count` = 0 at `ilseq:` and if s is NULL. [gbwctomb.c]
- 347 (low): mbrtoc16() stores an uninitialized value if the input is incomplete or s is NULL. Fix: Return right after the conversion if it returned -2 or if s is NULL, before wc is used. [garbage16.c]
- 146 (low): c32rtomb() and c16rtomb() turn lone surrogates into invalid UTF-8 instead of failing. Fix: Fail with EILSEQ in c32rtomb() for 0xd800 to 0xdfff, in c16rtomb() if a high surrogate isn't followed by a low one or a low one comes alone, and in mbrtoc32() if the result is a low surrogate. [c32surr.c]

## winsup/cygwin/nlsfuncs.cc

[Programs and details](../../prime/bugs/nlsfuncs/bugs.md)

- 293 (high): strcoll() and strxfrm() set errno to EILSEQ for invalid bytes, so sort gives up. Fix: Save and restore errno in lc_mbstowcs(), e.g. with save_errno. strcoll_l() and strxfrm_l() then only set it if the Windows function fails. [errno.c]
- 1666 (medium): All output of Windows programs in a pty is lost with LANG=cy_GB, ka_GE, kk_KZ or CP1125. Fix: Return CP_UTF8 at the end of `__eval_codepage_from_internal_charset()` if IsValidCodePage() refuses the code page, so that at least ASCII gets through. [winout.sh]
- 297 (medium): strcoll() reads past the end of a string that ends in the middle of a character. Fix: Pass strnlen (t, 5) + 1 instead of 6 to f_mbtowc, and if the conversion fails and `*t` is 0, only reset the state and try again, without advancing t. [overread.c]
- 1237 (medium): strcoll() returns 0 for different strings, so sort -u drops lines. Fix: If CompareStringEx() returns CSTR_EQUAL, return the result of strcmp() or wcscmp() instead. To stay consistent, strxfrm_l() and wcsxfrm_l() must append the string itself to the key. [collate.c]
- 90 (medium): az_AZ, bs_BA, uz_UZ, ff_SN and zh_HK get the wrong script. Fix: Add az-AZ, bs-BA, uz-UZ and ff-SN with their -Latn- names, and zh-HK with itself, to override_locale[], which is sorted by the first letter. [script.c]
- 1728 (medium): setlocale() never returns for a locale alias whose replacement isn't supported. Fix: In `__loadlocale()` in newlib/libc/locale/locale.c, return NULL after "restart" if locale is already tmp_locale. Also in newlib/libc/locale/locale.c. [aliasloop.c]
- 166 (medium): mn_MN uses the traditional Mongolian script instead of Cyrillic. Fix: Remove the entry for mn-MN. The enumeration then finds mn-MN itself first. [mongolian.c]
- 692 (medium): strftime ("%r") doesn't tell morning from evening in en_GB, and is empty in fa_IR. Fix: With DT_AMPM, let `__eval_datetimefmt()` append " %p" if the format had no "t". Use era->t_fmt_ampm only if it isn't empty. [ampm.c]
- 836 (low): nl_langinfo() returns garbage and a freed string for digits that the charset lacks. Fix: If f_wctomb() returns -1, store the ASCII digit '0' + i instead and advance the pointer by 1. [outdigit.c]
- 77 (low): Three-letter languages are taken for two-letter ones: tig_ER becomes Tigrinya, sat_IN Sanskrit. Fix: Also require that the searched name has a '-' after the compared letters: loc->search_iso639[iso639_end - iso639] == L'-'. [prefix.c]
- 561 (low): ja_JP@cjknarrow without a charset loses LC_MESSAGES and the era formats. Fix: In both functions, also cut off a `@cjk*` modifier if the name has no '.', as `__set_charset_from_locale()` does. [cjkmod.c]
- 260 (low): fr_FR and de_CH have no thousands separator, and decimal_point can be empty. Fix: After converting the decimal points and thousands separators of LC_NUMERIC and LC_MONETARY, replace an empty result for a non-empty wide string: U+202F by U+00A0 or a blank, U+2019 by "'", U+066B by "." and U+066C by ",". [thousands.c]
- 964 (low): currency_symbol is "EUR " with a trailing blank in de_DE and other locales. Fix: Store a copy of the first 3 characters of int_curr_symbol in the buffer and let currency_symbol point to that. [currency.c]
- 1416 (low): fnmatch() doesn't match Hungarian collating symbols such as [[.dz.]] and [[.lly.]]. Fix: Try the lengths from the longest element down to 2, and look up exactly that many characters with is_unicode_coll_elem()'s comparison. [collelem.c]
- 1338 (low): [[=x=]] matches characters that only begin with x when decomposed. Fix: Return 1 only if everything after the base character in both decompositions consists of combining marks (e.g. C3_NONSPACING from GetStringTypeW()), or if both decompositions are the same. [equiv.c]
- 604 (low): strftime ("%e %B") has the wrong case of the month in Russian, Polish, Czech and others. Fix: Add LOCALE_RETURN_GENITIVE_NAMES to the type in the loop for wmonth, and fill alt_month with the nominative. [genitive.c]
- 189 (low): setlocale() refuses no_NO.UTF-8 although a comment says that it works. Fix: Add { L"no-NO", L"nb-NO" } to override_locale[]. [nono.c]
- Listed elsewhere: 1770 (strfuncs.cc:965, envcharset.c), 1405 (libc/fnmatch.c:263, czech.c).

## winsup/cygwin/regex/regcomp.c

[Programs and details](../../prime/bugs/regex-regcomp/bugs.md)

- 1611 (high): regcomp(): brackets such as [éa], [а-я ] and [^é] lose characters or their ^. Fix: Let singleton() return OUT if the set is inverted, or has ranges, classes, icase or more than one wide character. Return the ASCII character only if nwides is 0, and the wide one only if there is no ASCII character. FreeBSD's main has such a version. [singleton.c]
- 1060 (high): regcomp() with REG_ICASE frees memory twice for letters like the Turkish ı. Fix: Call freeset(p, cs) before ordinary(p, ch), since ch is already a copy. If singleton() returns OUT for sets with icase, as in FreeBSD's main, this can't happen either. [icase.c]
- 840 (high): regcomp() without REG_EXTENDED rejects many non-ASCII letters, such as č, ą and Привет. Fix: Cast both GETNEXT() in p_simp_re() (lines 840 and 843) to uch, as FreeBSD's main does. In may_escape(), only call isalpha() for values below 0x80. [escape.c]
- 964 (high): regexec() reports the match one character too late for basic regexes starting with `x\?`. Fix: Emit the same six operations for `\?` in p_simp_re() as p_ere_exp() does for '?' (lines 589-594). (Tried.) [question.c]
- 1182 (high): \w in regcomp() doesn't match an underscore, and \W does. Fix: Add CHadd(p, cs, '_') after p_b_cclass_named(p, cs, "alnum"), as FreeBSD's main does. [word.c]
- 1544 (medium): In locales such as KOI8-R or ISO-8859-15, regexes with non-ASCII characters never match. Fix: Use the multibyte matcher, NC = 128 and code point ranges for every charset except ASCII, by replacing the tests of MB_CUR_MAX in regexec() (regexec.c), NC (utils.h) and p_b_term(). This was tried in a changed DLL. For ASCII, CHaddtype() must also skip values >= 0x80. Also in regex/regexec.c. [charset.c]
- 797 (medium): regcomp() rejects empty alternatives like (foo|), the empty regex, and a{0}. Fix: If p->gnuext is set, let p_branch_empty() return true without an error, and let p_branch_eat_delim() eat only one | at a time. This was tried in a changed DLL, and short regexes then agree with glibc. [empty.c]
- 1148 (medium): regcomp(): collation decides if a range is valid, but code points decide what matches. Fix: Check start <= finish in the multibyte case, as FreeBSD does and as the file did before commit 59241913330c; then [a-Z] fails instead of matching nothing. To be like glibc instead, CHIN1() in regex2.h would have to compare by collation. [range.c]
- 1040 (medium): REG_ICASE: [^а-я] and [^[:upper:]] match non-ASCII letters that they exclude. Fix: In CHIN() in regex2.h, combine the three CHIN1() results with && if cs->invert is set, as before commit 24f34edc2a5d. Also in regex/regex2.h. [inverted.c]
- 1314 (medium): regcomp() rejects a backslash before an ordinary letter, such as \d or \n. Fix: Let regcomp() pass PFLAG_LEGACY_ESC on Cygwin, so that may_escape() always returns true. This also removes the wrong isalpha() call. [backslash.c]
- 1472 (medium): regexec() hangs, or regcomp() fails, for \1 after a group repeated {0} times. Fix: In the REP(0, 0) case, mark the groups in the dropped operand as gone, and don't call dupl() for a back reference to one of them. Until the bugs of engine.c are fixed, regexec() can still report a wrong match for these. [zero.c]

## winsup/cygwin/regex/engine.c

[Programs and details](../../prime/bugs/regex-engine/bugs.md)

- 879 (high): regexec() crashes, hangs or matches behind the string with `\>`, \b or \B after é. Fix: If MB_CUR_MAX > 1, go back one character with stepback() and decode it with XMBRTOWC() to get c, instead of reading `*(start` - 1). In a Linux build of this code, that gave the right results. [prevchar.c]
- 793 (high): Alternatives, ? and {m,n} don't work in a regex with a back reference. Fix: Pass stopst instead of esub in that call, and skip O_CH in the first switch of backref(), as O_QUEST is. With this, random tests in a Linux build showed no more wrong matches. Also in newlib/libc/posix/engine.c. [altback.c]
- 381 (medium): regexec() reads on behind the string if a back reference's group didn't take part. Fix: At "recycle starting later", if m->coldp == stop, free everything and return REG_NOMATCH. [pastend.c]
- 782 (medium): regexec() overflows the stack with a star in a star and a back reference. Fix: In the cases O_PLUS and `OPLUS_`, save the old m->lastpos[] entry, and put it back if the nested backref() returns NULL. [nested.c]
- 783 (medium): regexec() with a back reference crashes on strings longer than about 12,000 characters. Fix: Keep the points to go back to in a list on the heap instead of recursing. The smallest change is to count the depth and return REG_ESPACE instead of crashing. [deep.c]
- 917 (medium): `\>` or \b directly before $ never matches at the end of the string. Fix: Repeat the steps for lines, word boundaries and \B at a position until the set of states doesn't change anymore. Also in newlib/libc/posix/engine.c. [anchors.c]
- 925 (medium): `\<`, `\>` and \b treat Cyrillic and many other letters as no word characters. Fix: In regex2.h, let ISWORD() use iswalnum((wint_t)(c)) again, but treat BADCHAR as no word character. In backref(), decode the characters before and after sp first. [iswalnum.c]
- 763 (medium): REG_ICASE is ignored when a back reference is compared. Fix: With REG_ICASE, compare character by character with towlower(), and go on in the string by the number of bytes that were compared there, as the two cases can differ in length. Also in newlib/libc/posix/engine.c. [icaseback.c]
- 522 (medium): regexec() returns wrong offsets for a repeated group with alternatives. Fix: After each repetition, check with walk(m, sep, rest, ss, es, false) == rest that more repetitions can match what is left. If not, try a shorter match for it, as the loop above does. Also in newlib/libc/posix/engine.c. [lastiter.c]
- 757 (low): regexec() gives up after about 100 back references that match the empty string. Fix: Restore m->lastpos[] when going back (see the bug in line 782), which ends endless repetitions, and remove the limit. [emptyback.c]
- 930 (low): With REG_NOTEOL, `\>` and \b don't match at the end of the string. Fix: Test c == OUT instead of flagch == EOL in the condition for EOW, and change ISEOW() for backref() in the same way. Also in newlib/libc/posix/engine.c. [noteol.c]
- 683 (low): With REG_NEWLINE and a back reference, ^ doesn't match after the last newline. Fix: Remove "sp < m->endp &&" from the condition of OBOL. Also in newlib/libc/posix/engine.c. [newlineend.c]

## winsup/cygwin/glob.cc

[Programs and details](../../prime/bugs/glob/bugs.md)

- 503 (high): glob() crashes if a pattern contains "[]" or "[!]" without another "]". Fix: In the condition of the search loop, don't stop at a "]" in the first place: (`*qpatrbsrch` != RBRACKET || qpatrbsrch == qpatnext) && `*qpatrbsrch` != EOS. With this, a Linux build with ASan and UBSan had no error and gave glibc's results for 800,000 random patterns of brackets. [bracket.c]
- 257 (high): glob() cuts off patterns after 8186 characters, and so long arguments from Windows programs. Fix: Allocate the pattern buffers in glob(), globexp2() and glob0() by the length of the pattern, and treat a path that is too long as no match. FreeBSD returns the original pattern instead, but then globify() in dcrt0.cc would have to remove the backslashes itself. Also reported for dcrt0.cc:267. [longarg.c]
- 351 (high): glob() with GLOB_BRACE drops everything from an unmatched "{" on. Fix: Call glob0 (pattern, pglob, limit) there, as FreeBSD does now. Also reported for dcrt0.cc:267. [brace.c]
- 410 (medium): glob() with GLOB_BRACE returns 0 if nothing matches, and hides all errors. Fix: Return at once if an alternative fails with anything but GLOB_NOMATCH. At the end, glob() should return GLOB_NOMATCH if gl_pathc hasn't grown; FreeBSD has globexp0() and globfinal() for that. [bracenomatch.c]
- 731 (medium): glob() ignores GLOB_ERR without an errfunc, and calls errfunc for regular files. Fix: Return 0 first if errno is ENOTDIR. Then return GLOB_ABORTED if there is an errfunc and it returns nonzero, or if GLOB_ERR is set, whether or not there is an errfunc. [globerr.c]
- 467 (medium): GLOB_TILDE doesn't work if the home directory has non-ASCII characters. Fix: Convert the user name with g_Ctoc() before getpwnam(), and the home directory with mbrtowi(), as FreeBSD does now. [tilde.c]
- 764 (medium): glob() leaves out files whose names aren't valid in the charset. Fix: Store (unsigned char) `*sc` together with a bit that marks it as a raw byte, and let g_Ctoc() write characters with that bit as one byte. FreeBSD's version without a mark would turn 0xfc into a valid "ü" here. [badname.c]
- 613 (medium): With GLOB_NOCHECK, glob() returns the pattern without its backslashes and braces. Fix: Pass the original string down and add a copy of it if nothing has matched, as FreeBSD does now. globify() in dcrt0.cc relies on the removal of the backslashes, so it then has to do that itself, and perhaps expand {a,b} without matches. cmdline.sh in the same directory shows the effects on arguments from cmd.exe. [nocheck.c]
- 501 (medium): glob() takes "^" in "[^a]" literally, so it returns the opposite files. Fix: Treat an unquoted "^" after "[" like NOT in the three comparisons in glob0(). [caret.c]
- 865 (medium): glob() practically never returns for many stars and a long repetitive name. Fix: Go back only to the last star, without recursion, as FreeBSD's match() does now with nextp and nextn. [stars.c]
- 317 (low): glob() with GLOB_BRACE overflows the stack with about 60 pairs of braces. Fix: Allocate patbuf in globexp2() with malloc() and the length of the pattern, which would also help against the cut patterns. [manybraces.c]
- 467 (low): With HOME=/, glob() expands "~/tmp" to "//tmp", a network server. Fix: Leave out a slash at the end of the home directory if the rest of the pattern begins with one. [homeroot.c]
- 199 (low): glob() takes brackets like "[[:]" literally, so they don't match. Fix: In check_classes_expr(), if the end is missing, set cptr back to the "[" and return LBRACKET, so that it is an ordinary character. [classopen.c]
- 918 (low): CYGWIN=glob:ignorecase has no effect on characters in brackets. Fix: If ignore_case_with_glob is set, compare the contents of the brackets with both the lower-case and the upper-case form of the character, and take it as matched if either fits. [ignorecase.c]
- 727 (low): glob() sets errno to 0. Fix: Save errno before line 727 and restore it if it is still 0 at the end, as FreeBSD does now. Line 813 should set a real error such as E2BIG. [errno0.c]
- 812 (low): GLOB_LIMIT lets glob() return one name more than gl_matchc allows. Fix: Use >= instead of > in the comparison. [limit.c]

## winsup/cygwin/glob_pattern_p.cc

[Programs and details](../../prime/bugs/glob_pattern_p/bugs.md)

- 22 (medium): glob_pattern_p() ignores backslash quoting, so its second argument has no effect. Fix: After a backslash, also skip the character behind it, unless that is the terminating NUL: `if (*++pattern) pattern++;`. [quoted.c]
- 17 (low): glob_pattern_p() treats a single unmatched '[' or ']' as a pattern. Fix: At an unquoted `[`, only set a flag and go on with the next character; at a `]`, return 1 only if the flag is set. Together with the fix for quoting, this gave the same results as glibc for all strings of up to 7 characters from `a\?*[]`. [bracket.c]

## winsup/cygwin/libc/fnmatch.c

[Programs and details](../../prime/bugs/libc-fnmatch/bugs.md)

- 82 (medium): fnmatch() overflows the stack with long strings, so dash crashes in case. Fix: Use alloca() only for small sizes, e.g. up to 64 KB, and otherwise malloc() the buffer and free it before returning. (Tried.) [longstring.c]
- 263 (medium): fnmatch(): [c], [a-z] and [[:alpha:]] take "ch" as one character in Czech, Hungarian etc. Fix: Start with a tlen of 1 instead of next_unicode_char(), compare the clen characters of each list element with the string, and set tlen to clen only if a longer [. .] element matches. The FNM_CASEFOLD loops must then fold clen and c2len characters, not tlen. (Tried.) Also reported for nlsfuncs.cc:1405. Also in glob.cc. [czech.c]
- 186 (medium): fnmatch() reads past the end of a pattern that ends in a backslash. Fix: Return FNM_NOMATCH if the character after the backslash is EOS, as FreeBSD does now, and in rangematch() return RANGE_ERROR if EOS follows the backslash. (Tried.) [backslash.c]
- 277 (medium): fnmatch() with FNM_CASEFOLD: [[:upper:]] matches nothing, [![:upper:]] everything. Fix: Don't change the string in place: fold a copy for the comparisons, and give iswctype() the original character. (Tried.) [upper.c]
- 299 (medium): fnmatch() with FNM_PATHNAME: an unclosed [ before a slash never matches itself. Fix: Return RANGE_ERROR instead of RANGE_NOMATCH there, which makes the [ literal, as POSIX says. (Removing the check would do what glibc does, which also accepts `"[!/]*"` for "abc"; Cygwin refuses that now.) (Tried.) [slash.c]
- 302 (low): fnmatch() takes a quoted `\[` in brackets as the start of [: or [. or [=. Fix: Only call check_classes_expr() if the character wasn't quoted, as FreeBSD does now, both for the start and for the end of a range. The change in line 302 was tried with a changed DLL. [quoted.c]
- 311 (low): fnmatch() in the C locale: [[=a=]] also matches A and ä. Fix: In is_unicode_equiv() in winsup/cygwin/nlsfuncs.cc, return test == eqv if `__get_current_collate_locale` ()->win_locale[0] is 0, which also fixes glob(). The same check in fnmatch.c was tried with a changed DLL. Also in glob.cc. [cequiv.c]
- Listed elsewhere: 98 (strfuncs.cc:460, fnmatch.c).

## winsup/cygwin/libc/strptime.cc

[Programs and details](../../prime/bugs/libc-strptime/bugs.md)

- 787 (high): strptime() crashes on input that doesn't match %F, %D, %x or %c. Fix: Add `if (!bp) return NULL;` right after the while loop. A DLL with this change passed the program. [crash.c]
- 299 (high): strptime() sets a wrong tm_wday for dates before 1970. Fix: Compute the weekday without a loop, as NetBSD does now: with y = year + 399, return (1 + 5 * (y % 4) + 4 * (y % 100) + 6 * (y % 400)) % 7. Also in newlib/libc/time/strptime.c. [wday.c]
- 488 (high): strptime() doesn't set tm_yday and tm_wday if the month is a name (%b, %B, %h). Fix: Write `ymd |= SET_MON;` in the case for 'B', 'b' and 'h'. NetBSD does this now, too. [month.c]
- 873 (medium): strptime() refuses spaces before numbers, so it can't read strftime()'s %e, %x, %X. Fix: Skip white space in `__conv_num()` before looking at the first digit, as get_number() does in glibc. [space.c]
- 903 (medium): strptime() takes the wrong month or weekday if its name begins with another name. Fix: Let find_string() look at all full and abbreviated names, and take the longest one that matches. Also in newlib/libc/time/strptime.c. [prefix.c]
- 412 (medium): strptime() reads nothing for %Ec, %Ex and %EX, but reports success. Fix: Only use era_d_t_fmt, era_d_fmt and era_t_fmt if they aren't empty, and otherwise c_fmt, x_fmt and X_fmt, as strftime() does. For %r, use "%I:%M:%S %p" if ampm_fmt is empty. [emptyera.c]
- 724 (medium): strptime() fails for %Z if the time zone is neither GMT nor the local one. Fix: Treat "UTC" like "GMT", and if the name is unknown, skip the word up to the next white space, as glibc does. [zone.c]
- 731 (medium): strptime() sets a wrong tm_gmtoff for %Z with daylight saving time. Fix: Take the offset of daylight saving time from the rules of the time zone if i is 1. The simple version is to add an hour, which is right for nearly all zones. [gmtoff.c]
- 772 (low): strptime() can't read %EY for years before the first era, such as 民前7年. Fix: Negate ei[cur].dir in get_era_info() where the end date is `"-*"`. [oldera.c]

## winsup/cygwin/libc/strfmon.c

[Programs and details](../../prime/bugs/libc-strfmon/bugs.md)

- 144 (high): strfmon() adds stray blanks to conversions that follow one with a field width. Fix: Set pad_size = 0 next to width = -1 at the start of each conversion, as FreeBSD does now. (Tried.) [width.c]
- 332 (high): strfmon("%!n") loses the minus sign in locales such as nl_NL, de_CH and hi_IN. Fix: In both blocks, also write signstr if SUPRESS_CURR_SYMBOL is set and sign_posn is 4. `__calc_left_pad()` should then ignore the symbol and its blank if "!" is given, or "%!#5n" doesn't align in hi_IN. FreeBSD still has this bug. [minus.c]
- 552 (high): strfmon() writes only the first byte of multibyte separators, so the result is invalid UTF-8. Fix: Keep both separators as strings, copy them with memcpy(), and make rslt large enough, as FreeBSD does now. In line 604, subtract strlen (localeconv ()->decimal_point) instead of 1, which FreeBSD doesn't do. (Tried.) [multibyte.c]
- 446 (high): strfmon_l() formats with the current locale instead of the one it is given. Fix: Pass the lc of vstrfmon_l() to `__setup_vars()`, `__calc_left_pad()` and `__format_grouped_double()`, as FreeBSD does now. asprintf() still uses the current locale, so the length of its decimal point must come from localeconv(). [withlocale.c]
- 578 (medium): strfmon() crashes or writes ".nf" for infinity and NaN. Fix: Before the call of asprintf(), set right_prec = 0 if the value isn't finite. Tried with a changed DLL: it works. FreeBSD still has this bug. [infinity.c]
- 478 (medium): strfmon() writes negative amounts in parentheses in the C locale, without a minus sign. Fix: Use `*sign_posn` = 1 as the default, as FreeBSD does now. [clocale.c]
- 247 (medium): strfmon("%i") writes a trailing or a doubled blank. Fix: Cut currency_symbol after three characters, as FreeBSD does now. That alone turns "USD 1.50" in en_US into "USD1.50", so also set int_p_sep_by_space and int_n_sep_by_space to 1 in winsup/cygwin/nlsfuncs.cc, as glibc's en_US does. [intl.c]
- 495 (medium): strfmon("%#5n") doesn't align positive amounts with negative ones in parentheses. Fix: In `__calc_left_pad()`, add a case 0 that counts one character if IS_NEGATIVE is set, as FreeBSD does now. (FreeBSD and POSIX's examples also have a blank after the positive amount, for the ")"; glibc doesn't.) [paren.c]
- 339 (medium): strfmon() puts the blank on the wrong side of the minus sign in nl_NL, hi_IN etc. Fix: In nlsfuncs.cc, store 2 as n_sep_by_space and int_n_sep_by_space if LOCALE_INEGCURR is 12, or 13 ("1.1- $", which has the same problem by its definition). [signspace.c]
- 636 (low): strfmon("%#5.0n") writes one fill character too many if digits are grouped. Fix: Move "if (right_prec == 0) padded--;" behind the if/else, so that it applies to both branches. Tried with a changed DLL: it works. FreeBSD still has this bug. [leftprec.c]

## winsup/cygwin/math/powl.c

[Programs and details](../../prime/bugs/math-powl/bugs.md)

- 46 (high): powl() and all other long double arithmetic has only double precision in pthreads. Fix: Call fesetenv (FE_DFL_ENV) in pthread_wrapper() in winsup/cygwin/create_posix_thread.cc, before `_my_tls.init_thread()`. Tried. Better, let it set the environment of the thread that called pthread_create(), as on Linux. [thread.c]
- 46 (medium): powl() with a fractional exponent is off by up to about 13000 ulp. Fix: In pow.def.h, calculate log2(x) as a sum of a high and a low part with a table, multiply both by y, and give exp2 the integer and the fraction separately, as glibc's sysdeps/x86_64/fpu/e_powl.S does. newlib/libm/ld80/e_powl.c isn't a good replacement: it keeps intermediate results in static variables, so it isn't safe with threads. [fraction.c]
- 46 (medium): powl() with a large integer exponent is much less exact than pow(). Fix: Once the general path has extra precision (see the bug with fractional exponents), use `__powil()` only for small |y|, as glibc does. Independently of that, take the reciprocal of the result instead of that of x, unless the power overflows, as mingw-w64's current powi.def.h does. [integer.c]
- 46 (medium): powl() never sets ERANGE, and poles and domain errors raise no exception flag. Fix: For finite arguments, set errno to ERANGE if the result is infinite, or if it is 0 and x isn't. Return 1.0L / 0.0L with the right sign for poles and (x - x) / (x - x) for the domain error, so that the flags get raised. Also in math/exp.def.h, math/exp2l.S, math/log10l.S, math/log1pl.S, math/log2l.S. [errno.c]
- Listed elsewhere: 46 (math/expm1l.c:46, nan_errno.c).

## winsup/cygwin/math/expm1l.c

[Programs and details](../../prime/bugs/math-expm1l/bugs.md)

- 46 (high): expm1l() returns x / ln(2) instead of e^x - 1 if 0 < |x| < ln(2). Fix: In winsup/cygwin/math/expm1.def.h line 68, write `__x86_64__` instead of `_x86_64__`. With a DLL changed like that, 20000 random arguments differed from glibc by at most 3 units in the last place. Commit a1f347c0d5b8 (April 2026, for aarch64) added the faulty #if. [small.c]
- 46 (low): expm1l() doesn't raise FE_OVERFLOW when it overflows, and once not even ERANGE. Fix: In exp.def.h, compare with `x >= __FLT_MAXLOG`, and raise the flag by multiplying a volatile huge number with itself, as the fork already does in tgammal.c and nextafterl.c. Also in math/coshl.c, math/exp.def.h, math/sinhl.c. [overflow.c]
- 46 (low): expm1l() sets errno to EDOM for a NaN argument. Fix: Remove `errno = EDOM;` from the FP_NAN branch of expm1.def.h. The same applies to the other files listed; exp.def.h also sets ERANGE for infinite arguments, which is wrong, too. Also reported for math/powl.c:46, math/acoshl.c:46. Also in math/acosh.def.h, math/cos.def.h, math/coshl.c, math/exp.def.h, math/pow.def.h, 3 more. [nan_errno.c]

## winsup/cygwin/math/acoshl.c

[Programs and details](../../prime/bugs/math-acoshl/bugs.md)

- 46 (medium): acoshl(INFINITY) returns NaN and sets errno to EDOM instead of returning infinity. Fix: In the FP_INFINITE branch of acosh.def.h, return x and don't set errno. mingw-w64, where the file is from, now returns INFINITY there, too. [infinity.c]
- 46 (medium): acoshl(x) for x just above 1 has only 10 to 15 correct digits. Fix: Use t = x - 1 and return `__fast_log1pl` (t + `__fast_sqrtl` (t * (t + 2))), as FreeBSD does below 2. In a Linux copy of the code with 20000 random numbers per power of two, this was within 3 units of glibc's result for x - 1 from 2^-63 to 2^32. [near1.c]
- 46 (low): acoshl(x) with x < 1 doesn't raise FE_INVALID. Fix: Calculate the NaN at run time in a way that the compiler can't fold, e.g. return `__fast_sqrtl` (-1.0L), which is an asm statement, or call feraiseexcept (FE_INVALID). Also in math/atanhl.c, math/cos.def.h, math/log.def.h, math/sin.def.h, math/sqrt.def.h. [invalid.c]
- Listed elsewhere: 46 (math/expm1l.c:46, nan_errno.c).
