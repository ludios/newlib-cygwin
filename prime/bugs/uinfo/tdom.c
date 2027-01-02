/* Linux: gcc -o /tmp/tdom uinfo/tdom.c && /tmp/tdom
   The code that prepares and searches the list of domains of "db_enum:", copied
   from cygheap_pwdgrp::nss_init_line() in uinfo.cc and pg_ent::nss_db_enum_tdom()
   in local_includes/pwdgrp.h, with "db_enum: domain1 domain2 domain3". */
#include <stdio.h>
#include <wchar.h>
#include <stdbool.h>
static wchar_t enum_tdoms[] = L"domain1 domain2 domain3 ";
static bool
nss_db_enum_tdom (wchar_t *domain)
{
  for (const wchar_t *td = enum_tdoms; td && *td; td = wcschr (td, L'\0'))
    if (!wcscasecmp (td, domain))
      return true;
  return false;
}
int main (void)
{
  wchar_t *spc;
  /* Convert string to REG_MULTI_SZ-style. */
  while ((spc = wcsrchr (enum_tdoms, L' ')))
    *spc = L'\0';
  wchar_t *d[] = { L"domain1", L"domain2", L"domain3" };
  for (int i = 0; i < 3; i++)
    printf ("%s accounts of %ls are %senumerated\n", nss_db_enum_tdom (d[i]) ? "ok" : "BUG", d[i], nss_db_enum_tdom (d[i]) ? "" : "not ");
  return 0;
}
