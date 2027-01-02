/* In a key with many subkeys, readdir() can return "@%val" for the default value although no subkey has that name. */
#include "reg.h"
static unsigned hash (const wchar_t *s) { unsigned long h = 1; for (; *s; s++) h = towupper (*s) + (h << 6) + (h << 16) - h; return h; }
int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  HKEY k = make_key (L"atval"); wchar_t name[16]; int i;
  for (i = 0; i < 100000; i++) { swprintf (name, 16, L"%d", i); unsigned h = hash (name); if (((h >> 3) & 1023) == 0 && (h & 3) == 1) break; }
  sub_key (k, name); set_value (k, L"", REG_SZ, L"x", 4); RegCloseKey (k);
  DIR *d = opendir (BASE "/atval"); struct dirent *e;
  while ((e = readdir (d))) if (e->d_name[0] == '@') printf ("%s: next to subkey \"%ls\", readdir() returned \"%s\" for the default value, expected \"@\"\n", strcmp (e->d_name, "@") ? "BUG" : "ok", name, e->d_name);
  closedir (d); drop_key (L"atval");
  return 0;
}
