/* In locales like nl_NL, the blank is on the wrong side of the minus sign. */
#include "common.h"
int main ()
{
  char b[200];
  setvbuf (stdout, NULL, _IONBF, 0);
  set ("nl_NL.UTF-8");
  strfmon (b, sizeof b, "%n", -12.5);
  check ("nl_NL: strfmon (\"%n\", -12.5)", b, "\u20ac -12,50");
  printf ("n_cs_precedes %d, n_sep_by_space %d, n_sign_posn %d\n", localeconv ()->n_cs_precedes, localeconv ()->n_sep_by_space, localeconv ()->n_sign_posn);
#ifdef __CYGWIN__
  extern __attribute__ ((ms_abi)) int GetCurrencyFormatEx (const wchar_t *, unsigned, const wchar_t *, const void *, wchar_t *, int);
  wchar_t w[100];
  GetCurrencyFormatEx (L"nl-NL", 0, L"-12.5", NULL, w, 100);
  printf ("Windows itself writes \"%ls\"\n", w);
#endif
}
