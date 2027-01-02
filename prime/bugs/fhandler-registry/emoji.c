/* readdir() returns wrong names for keys and values whose names have characters beyond U+FFFF. */
#include "reg.h"
#include <locale.h>
int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0); setlocale (LC_ALL, "C.UTF-8");
  HKEY k = make_key (L"emoji"); sub_key (k, L"a\xd83d\xde00"); RegCloseKey (k);
  DIR *d = opendir (BASE "/emoji"); struct dirent *e; struct stat st;
  while ((e = readdir (d)))
    if (e->d_name[0] != '.')
      {
	char p[1000]; snprintf (p, sizeof p, "%s/emoji/%s", BASE, e->d_name);
	int r = stat (p, &st);
	printf ("%s: readdir() returned \"", strcmp (e->d_name, "a\xf0\x9f\x98\x80") || r ? "BUG" : "ok");
	for (char *c = e->d_name; *c; c++) printf (*c > 32 && *c < 127 ? "%c" : "\\x%02x", (unsigned char) *c);
	printf ("\", expected \"a\\xf0\\x9f\\x98\\x80\"; stat() of it: %s\n", r ? strerror (errno) : "success");
      }
  closedir (d);
  printf ("stat() of the right name: %s\n", stat (BASE "/emoji/a\xf0\x9f\x98\x80", &st) ? strerror (errno) : "success");
  drop_key (L"emoji");
  return 0;
}
