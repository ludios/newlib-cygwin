/* Helpers of the programs here: compile a regex, match it, and compare.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <regex.h>
#include <unistd.h>
#include <signal.h>
static int bugs;
/* Expects a match from SO to EO of S, or none if SO is -1.  */
static void check (const char *loc, const char *re, int flags, const char *s, int so, int eo)
{
  regex_t r; regmatch_t m[1] = {{ -1, -1 }}; char got[200], want[50];
  if (!setlocale (LC_ALL, loc)) { printf ("no locale %s\n", loc); return; }
  int rc = regcomp (&r, re, flags);
  if (rc) { char msg[100]; regerror (rc, NULL, msg, sizeof msg); sprintf (got, "regcomp fails: %s", msg); }
  else
    {
      rc = regexec (&r, s, 1, m, 0);
      sprintf (got, rc ? "no match" : "match %d-%d", (int) m[0].rm_so, (int) m[0].rm_eo);
      regfree (&r);
    }
  sprintf (want, so < 0 ? "no match" : "match %d-%d", so, eo);
  int bad = strcmp (got, want); bugs += !!bad;
  printf ("%s %s /%s/%s on \"%s\": %s, expected %s\n", bad ? "BUG" : "ok ", loc, re, flags & REG_ICASE ? "i" : "", s, got, want);
}
#define E REG_EXTENDED
#define I REG_ICASE
#define U "en_US.UTF-8"
#define START setvbuf (stdout, NULL, _IONBF, 0)
