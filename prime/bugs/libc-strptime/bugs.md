# Bugs found in winsup/cygwin/libc/strptime.cc

[README.md](../README.md) explains this.

## strptime() crashes on input that doesn't match %F, %D, %x or %c

- Line 787, high, ran on Windows.
- Problem: %F, %D, %x and %c note that year, month and day are set even if the recursive call fails. The code after the loop still runs then, and uses tm->tm_mon as an index into `_DAYS_BEFORE_MONTH`. If the program hasn't initialized its struct tm, which it needn't do for a call that fails, this reads far outside of the array; a large old tm_year instead makes first_day() loop for many seconds.
- Example: struct tm tm; (contains garbage) strptime ("hello", "%F", &tm) ends with SIGSEGV. With a large tm_year it takes 8 s. Expected: NULL at once, as on Linux.
- Fix: Add `if (!bp) return NULL;` right after the while loop. A DLL with this change passed the program.
- Run: `./run libc-strptime/crash.c`
- Printed:

		BUG: strptime ("hello", "%F", &tm) crashes with signal 11, expected NULL

## strptime() sets a wrong tm_wday for dates before 1970

- Line 299, high, ran on Windows.
- Problem: first_day() starts with Thursday and only adds up the years since 1970, so it returns Thursday for the first day of every earlier year. The same loop takes very long for huge years: in th_TH.UTF-8, "%x" with the input "05/01/2000000000" took 15 s.
- Example: strptime ("1969-07-20", "%Y-%m-%d", &tm) sets tm_wday to 1 (Monday). It was a Sunday, and Linux sets 0.
- Fix: Compute the weekday without a loop, as NetBSD does now: with y = year + 399, return (1 + 5 * (y % 4) + 4 * (y % 100) + 6 * (y % 400)) % 7.
- Also in: newlib/libc/time/strptime.c
- Run: `./run libc-strptime/wday.c`
- Printed:

		BUG: strptime ("1969-07-20", "%Y-%m-%d") sets tm_wday to 1, expected 0

## strptime() doesn't set tm_yday and tm_wday if the month is a name (%b, %B, %h)

- Line 488, high, ran on Windows.
- Problem: The case for month names sets the flag SET_WDAY instead of SET_MON. So the code after the loop doesn't know that the month was read, and believes that the weekday was. tm_yday and tm_wday keep their old values, although they are computed if the month is a number.
- Example: strptime ("15 Mar 2024", "%d %b %Y", &tm) leaves tm_yday and tm_wday at 0 (January 1, Sunday). Linux sets 74 and 5, and so does Cygwin for "15 03 2024" with "%d %m %Y". %c in en_GB.UTF-8 doesn't set tm_wday for the same reason.
- Fix: Write `ymd |= SET_MON;` in the case for 'B', 'b' and 'h'. NetBSD does this now, too.
- Run: `./run libc-strptime/month.c`
- Printed:

		BUG: strptime ("15 Mar 2024", "%d %b %Y") = success sets tm_yday = 0, tm_wday = 0, expected 74 and 5

## strptime() refuses spaces before numbers, so it can't read strftime()'s %e, %x, %X

- Line 873, medium, ran on Windows.
- Problem: `__conv_num()` fails if the first character isn't a digit, while glibc skips white space before each number. But strftime() pads %e, %k and %l with a space, and Cygwin's own formats for %x, %X, %r and %c use these in many locales, such as en_US, zh_CN and nl_NL. So strptime() can't read the days 1 to 9, or the hours 1 to 9, that strftime() wrote with the same format.
- Example: In en_US.UTF-8, strftime ("%x") writes "01/ 5/2024", and strptime ("01/ 5/2024", "%x", &tm) returns NULL. In the C locale, so do " 9:07 AM" with "%l:%M %p" and "202401 5" with "%Y%m%e". Linux reads all of them.
- Fix: Skip white space in `__conv_num()` before looking at the first digit, as get_number() does in glibc.
- Run: `./run libc-strptime/space.c`
- Printed:

		BUG: en_US.UTF-8: strptime ("01/ 5/2024", "%x") returned NULL, expected a pointer to the end

## strptime() takes the wrong month or weekday if its name begins with another name

- Line 903, medium, ran on Windows.
- Problem: find_string() returns the first name that the input begins with, while glibc takes the longest one. So in cs_CZ July (červenec) becomes June (červen), in vi_VN the months Thg10 to Thg12 become January (Thg1), and in tr_TR Pazartesi and Cumartesi become Sunday and Friday. About 40 locales have such names.
- Example: In vi_VN.UTF-8, strptime ("05 Thg12 2024", "%d %b %Y", &tm) succeeds, sets January of the year 2, and leaves " 2024". Expected: December 2024, and a pointer to the end.
- Fix: Let find_string() look at all full and abbreviated names, and take the longest one that matches.
- Also in: newlib/libc/time/strptime.c
- Run: `./run libc-strptime/prefix.c`
- Printed:

		BUG: vi_VN.UTF-8: strptime ("05 Thg12 2024", "%d %b %Y") leaves " 2024", tm_mon = 0, tm_wday = 0, expected "", tm_mon = 11

## strptime() reads nothing for %Ec, %Ex and %EX, but reports success

- Line 412, medium, ran on Windows.
- Problem: The locale's formats for eras are empty strings in the C locale and nearly all others. strptime() uses them as they are, so it reads nothing, sets nothing and returns a pointer to the beginning, which isn't NULL. strftime() and glibc use the normal format then. %r does the same in fa_IR, where its format is empty.
- Example: strptime ("03/15/24", "%Ex", &tm) in the C locale returns a pointer to the beginning and leaves the date at 0. Linux returns a pointer to the end and sets March 15, 2024.
- Fix: Only use era_d_t_fmt, era_d_fmt and era_t_fmt if they aren't empty, and otherwise c_fmt, x_fmt and X_fmt, as strftime() does. For %r, use "%I:%M:%S %p" if ampm_fmt is empty.
- Run: `./run libc-strptime/emptyera.c`
- Printed:

		BUG: strptime ("03/15/24", "%Ex") returned a pointer to the beginning, tm_mday = 0, tm_hour = 0, expected a pointer to the end, and the date or time

## strptime() fails for %Z if the time zone is neither GMT nor the local one

- Line 724, medium, ran on Windows.
- Problem: %Z only accepts "GMT" and the two names in tzname. Even "UTC" makes the whole call fail, unless the local zone has that name. glibc accepts any word and ignores it, and NetBSD and FreeBSD know at least UTC.
- Example: With TZ=EST5EDT,M3.2.0,M11.1.0, strptime ("2024-06-05 12:00 UTC", "%Y-%m-%d %H:%M %Z", &tm) returns NULL. On Linux it returns a pointer to the end.
- Fix: Treat "UTC" like "GMT", and if the name is unknown, skip the word up to the next white space, as glibc does.
- Run: `./run libc-strptime/zone.c`
- Printed:

		BUG: strptime ("2024-06-05 12:00 UTC", "%Y-%m-%d %H:%M %Z") returned NULL, expected a pointer to the end

## strptime() sets a wrong tm_gmtoff for %Z with daylight saving time

- Line 731, medium, ran on Windows.
- Problem: If the name is that of daylight saving time, %Z sets tm_isdst to 1 and tm_zone to that name, but tm_gmtoff to -timezone, which is the offset of standard time. Whoever uses tm_gmtoff, such as strftime ("%z") or timegm (&tm) - tm.tm_gmtoff, is wrong by an hour. Linux doesn't set these fields for %Z at all.
- Example: With TZ=EST5EDT,M3.2.0,M11.1.0, reading "2024-06-05 12:00 EDT" sets tm_gmtoff to -18000, and strftime ("%H:%M %Z %z") then writes "12:00 EDT -0500". Expected: -14400 and "12:00 EDT -0400", as localtime() sets them.
- Fix: Take the offset of daylight saving time from the rules of the time zone if i is 1. The simple version is to add an hour, which is right for nearly all zones.
- Run: `./run libc-strptime/gmtoff.c`
- Printed:

		BUG: strptime ("... EDT", "... %Z") sets tm_isdst = 1, tm_gmtoff = -18000, and strftime () writes "12:00 EDT -0500", expected tm_gmtoff = -14400, "12:00 EDT -0400"

## strptime() can't read %EY for years before the first era, such as 民前7年

- Line 772, low, ran on Windows.
- Problem: The last era of zh_TW and ja_JP counts backwards: it has the direction '+', but ends at `"-*"`, the beginning of time. get_era_info() swaps start and end for that, but keeps the direction 1, so the computed year is too late, and the check after it returns NULL. glibc 2.44 has the same defect, but by the definition of eras in POSIX, and by what strftime() writes, the input is valid.
- Example: In zh_TW.UTF-8, strftime ("%EY") writes 1905 as "民前7年", and strptime ("民前7年", "%EY", &tm) returns NULL. Expected: tm_year = 5. Only 民前1年 works.
- Fix: Negate ei[cur].dir in get_era_info() where the end date is `"-*"`.
- Run: `./run libc-strptime/oldera.c`
- Printed:

		BUG: strptime ("民前7年", "%EY") returned NULL, tm_year = 1917, expected a pointer and 5

## What else was checked

I read the whole file, compared it with today's NetBSD and glibc, compared about 190 calls with Linux, and read back what strftime() writes in all locales; a DLL with tentative fixes passed the programs of all bugs except the two about %Z, whose fixes I didn't try. The allocation of eras and alternative digits, %C with %y, %j, %p, field widths, and the fork's change to %s turned out to be right. Left out as missing features: %z, %G, %g, %V, flags such as %-d, %OB, ordinary digits for %Od in ja_JP, and the week numbers %U and %W, which are read but ignored, as a comment says. In locales with a 24-hour clock such as en_GB, %r also loses AM/PM, but the cause is the format without %p that nlsfuncs.cc makes, and the notes of that file's agent already have it.
