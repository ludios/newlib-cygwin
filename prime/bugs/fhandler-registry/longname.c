/* readdir() returns "@" or garbage for a value with a name of 256 characters or more. */
#include "reg.h"
static void dirty (int c) { volatile char b[20000]; memset ((void *) b, c, sizeof b); }
int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int len = 255; len <= 257; len++)
  for (int other = 0; other < 2; other++)
    {
      HKEY k = make_key (L"longname"); wchar_t n[400]; for (int i = 0; i < len; i++) n[i] = L'b'; n[len] = 0;
      if (other) set_value (k, L"other", REG_SZ, L"x", 4);
      set_value (k, n, REG_SZ, L"x", 4); RegCloseKey (k);
      DIR *d = opendir (BASE "/longname"); struct dirent *e;
      for (;;)
	{
	  dirty ('Z'); e = readdir (d); if (!e) break;
	  if (e->d_name[0] == '.') continue;
	  struct stat st; char p[2000]; snprintf (p, sizeof p, "%s/longname/%s", BASE, e->d_name); int r = lstat (p, &st);
	  printf ("%s: length %d: readdir() returned a name of %zu bytes, \"%.60s\", lstat(): %s\n", r || e->d_name[0] == '@' ? "BUG" : "ok", len, strlen (e->d_name), e->d_name, r ? strerror (errno) : "success");
	}
      closedir (d);
    }
  drop_key (L"longname");
  return 0;
}
