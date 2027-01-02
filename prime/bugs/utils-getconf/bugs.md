# Bugs found in winsup/utils/getconf.c

[README.md](../README.md) explains this.

## getconf ULONG_MAX and getconf ULLONG_MAX print -1

- Line 174, medium, ran on Windows.
- Problem: The table stores every constant in a signed long long, and print_longvar() prints it with %lld. ULONG_MAX and ULLONG_MAX don't fit into that, so both are printed as -1, with exit status 0. getconf -a has the same wrong values.
- Example: getconf ULONG_MAX prints -1 on x86_64. Linux prints 18446744073709551615.
- Fix: Add a type for unsigned constants to conf_variable, use it for ULONG_MAX and ULLONG_MAX, and print such values with %llu.
- Run: `./run utils-getconf/unsigned_max.sh`
- Printed:

		BUG: getconf ULONG_MAX printed '-1', ULLONG_MAX '-1', expected 18446744073709551615

## getconf hides pathconf() errors: a missing file gives "undefined" and status 0

- Line 492, medium, ran on Windows.
- Problem: If pathconf() fails, printvar() prints "undefined" without looking at errno, unless -a was given, and main() returns 0. So a missing or unreachable file looks like a valid file whose limit is undefined. POSIX says that after an error nothing goes to stdout and the exit status is above 0; its example script for getconf PATH_MAX relies on that.
- Example: getconf NAME_MAX /nonexistent prints "undefined" and exits with 0. Linux prints "getconf: pathconf: /nonexistent: No such file or directory" on stderr and exits with 3. An empty pathname does the same.
- Fix: In the PATHCONF case, call error (EXIT_FAILURE, errno, "%s", pathname) if errno is neither 0 nor EINVAL. Keep "undefined" for EINVAL, because Cygwin's pathconf() sets it if a variable doesn't apply to an existing file, such as PIPE_BUF for a regular file. NetBSD's current getconf reports these errors, too.
- Run: `./run utils-getconf/pathconf_error.sh`
- Printed:

		BUG: getconf NAME_MAX /nonexistent printed 'undefined' and exited with 0, expected nothing on stdout and a status > 0

## getconf doesn't know NL_LANGMAX, `_POSIX2_EXPR_NEST_MAX` and POSIX2_EXPR_NEST_MAX, because the table misspells them

- Line 178, medium, ran on Windows.
- Problem: Three names in the table have typos: "ML_LANGMAX" (line 178), `"_POSIX2_EXPR_NEXT_MAX"` (line 149) and "POSIX2_EXPR_NEXT_MAX" (line 189). So getconf rejects the right names, and only accepts the misspelled ones, which getconf -a prints, too. POSIX requires both EXPR_NEST_MAX names.
- Example: getconf `_POSIX2_EXPR_NEST_MAX` prints `"getconf: Unrecognized variable `_POSIX2_EXPR_NEST_MAX'"` and exits with 1. Linux prints 32 and exits with 0.
- Fix: Correct the three strings to NL_LANGMAX, `_POSIX2_EXPR_NEST_MAX` and POSIX2_EXPR_NEST_MAX.
- Run: `./run utils-getconf/wrong_names.sh`
- Printed:

		BUG: getconf NL_LANGMAX printed 'getconf: Unrecognized variable `NL_LANGMAX'' and exited with 1, expected a number and 0

## getconf `_POSIX_SS_REPL_MAX` and four `_POSIX_TRACE_*_MAX` names print two contradictory lines

- Line 287, low, ran on Windows.
- Problem: Five names are in the table twice, once as a constant of `<limits.h>` and once as a sysconf() variable: `_POSIX_SS_REPL_MAX` and `_POSIX_TRACE_{EVENT_NAME,NAME,SYS,USER_EVENT}_MAX` (lines 130, 138-141, 287, 305, 308-310). main() doesn't stop at the first match, so it prints both values. A script that reads the value gets two lines.
- Example: getconf `_POSIX_SS_REPL_MAX` prints "4" and then "undefined". It should print one value.
- Fix: Rename the five SYSCONF rows to SS_REPL_MAX, TRACE_EVENT_NAME_MAX etc., as `<limits.h>` calls the real limits, or remove them.
- Run: `./run utils-getconf/two_values.sh`
- Printed:

		BUG: getconf _POSIX_SS_REPL_MAX printed 2 lines (4 undefined), expected 1

## getconf rejects -vSPECIFICATION without a space

- Line 545, low, ran on Windows.
- Problem: The option string is "ahvV", so -v takes no argument, and main() takes the specification from the first operand instead. If the specification is attached to -v, getopt_long() reads its letters as options. POSIX requires utilities to accept an attached option-argument, and glibc's getconf does.
- Example: getconf -vPOSIX_V7_LP64_OFF64 INT_MAX prints "getconf: unknown option -- P" and exits with 1. Linux prints 2147483647 and exits with 0.
- Fix: Use "ahv:V", store optarg in a variable, compare that with spec_table, and don't skip an operand for it any more.
- Run: `./run utils-getconf/attached_spec.sh`
- Printed:

		BUG: getconf -vPOSIX_V7_LP64_OFF64 INT_MAX printed 'getconf: unknown option -- P Try `getconf --help' for more information.' and exited with 1, expected 2147483647 and 0

## getconf -a prints the word "undefined" as the value of 20 confstr() variables

- Line 462, low, ran on Windows.
- Problem: Commit 35ba7d147df8 made getconf -a print an empty value for undefined variables, as glibc does, but only for sysconf() and pathconf(). The confstr() case still prints "undefined". So a program that parses the list takes that word for the compiler flags of an environment that isn't supported.
- Example: getconf -a | grep POSIX_V7_ILP32_OFF32_CFLAGS prints "undefined" as the value. Linux prints an empty value, as Cygwin itself does for ARG_MAX.
- Fix: Use a_flag ? "" : "undefined" in the CONFSTR case (lines 462 and 471), too.
- Run: `./run utils-getconf/all_undefined.sh`
- Printed:

		BUG: getconf -a printed the value 'undefined' 20 times, expected 0, e.g. 'POSIX_V7_ILP32_OFF32_CFLAGS         undefined', but 'ARG_MAX                             '

## What else was checked

I checked every table row against unistd.h, limits.h and the tables in sysconf.cc, all code paths, the POSIX.1-2024 page, and today's getconf of NetBSD, FreeBSD and glibc; all six bugs were shown on Windows, and the same scripts print ok on Linux. Not bugs: a usage error for `getconf PATH_MAX` without a pathname or `getconf ARG_MAX /` (glibc does the same), separate lists for `-a` with and without a pathname (documented), and "undefined" for variables that don't apply to an existing file. Not reported, because they aren't in this file or are missing features: winsup/doc/utils.xml still says that -v only supports the ILP32_OFFBIG specifications, which the 64-bit getconf rejects, and the names NPROCESSORS_CONF and NPROCESSORS_ONLN (without the underscore), which POSIX.1-2024 requires and glibc 2.44 has, are unknown. Nothing was left unsettled.
