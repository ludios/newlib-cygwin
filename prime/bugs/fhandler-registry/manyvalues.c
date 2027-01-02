/* readdir() of a registry key with more than 2047 values, or with more than
   65533 subkeys, leaves out some of the values. */
#include "reg.h"
int main (int argc, char **argv)
{
  int n = argc > 1 ? atoi (argv[1]) : 5000;
  setvbuf (stdout, NULL, _IONBF, 0);
  HKEY k = make_key (L"manyvalues");
  for (int i = 0; i < n; i++)
    {
      wchar_t name[16]; swprintf (name, 16, L"v%05d", i);
      set_value (k, name, REG_DWORD, &i, 4);
    }
  RegCloseKey (k);
  char *seen = calloc (n, 1); int count = 0, dirs = 0, first = -1;
  DIR *d = opendir (BASE "/manyvalues"); struct dirent *e;
  while ((e = readdir (d)))
    if (e->d_name[0] == 'v')
      { seen[atoi (e->d_name + 1)] = 1; count++; if (e->d_type == DT_DIR) dirs++; }
  closedir (d);
  for (int i = 0; i < n; i++) if (!seen[i]) { first = i; break; }
  drop_key (L"manyvalues");
  printf ("%s: readdir() returned %d values of %d, the first missing one is number %d; %d of them have DT_DIR\n",
	  count == n && !dirs ? "ok" : "BUG", count, n, first, dirs);
  k = make_key (L"manykeys"); n = 65540; count = 0;
  for (int i = 0; i < n; i++) { wchar_t name[16]; swprintf (name, 16, L"k%05d", i); sub_key (k, name); }
  for (int i = 0; i < 5; i++) { wchar_t name[16]; swprintf (name, 16, L"v%d", i); set_value (k, name, REG_DWORD, &i, 4); }
  RegCloseKey (k);
  d = opendir (BASE "/manykeys");
  while ((e = readdir (d))) if (e->d_name[0] == 'v') count++;
  closedir (d); drop_key (L"manykeys");
  printf ("%s: in a key with %d subkeys, readdir() returned %d values of 5\n", count == 5 ? "ok" : "BUG", n, count);
  return 0;
}
