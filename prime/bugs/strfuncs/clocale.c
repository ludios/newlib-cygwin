/* In a program that doesn't call setlocale(), a name with a byte that isn't
   valid UTF-8 comes back changed from readdir() and getcwd(). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/stat.h>
static void hex (const char *s) { for (; *s; s++) printf (*s > 32 && *s < 127 && *s != '\\' ? "%c" : "\\x%02x", (unsigned char) *s); }
static int bad;
static void test (const char *loc, const char *name)
{
  if (loc) setlocale (LC_ALL, loc);
  close (open (name, O_CREAT | O_RDWR, 0666));
  DIR *d = opendir ("."); struct dirent *e;
  while ((e = readdir (d)))
    if (e->d_name[0] != '.')
      {
	int ok = !strcmp (e->d_name, name); bad |= !ok;
	printf ("%s: %s: created ", ok ? "ok" : "BUG", loc ?: "no setlocale()"); hex (name); printf (", readdir() returned "); hex (e->d_name); puts ("");
      }
  closedir (d);
  unlink (name);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char dir[] = "/tmp/clocaleXXXXXX", buf[4096]; mkdtemp (dir); chdir (dir);
  test (NULL, "r\xe9sum\xe9.txt");
  mkdir ("d\xe9", 0777); chdir ("d\xe9"); getcwd (buf, sizeof buf); chdir (".."); rmdir ("d\xe9");
  int ok = !strcmp (strrchr (buf, '/') + 1, "d\xe9"); bad |= !ok;
  printf ("%s: no setlocale(): after chdir (\"d\\xe9\"), getcwd() returned ", ok ? "ok" : "BUG"); hex (buf); puts ("");
  test ("C.UTF-8", "r\xe9sum\xe9.txt");
#ifdef __CYGWIN__
  test ("en_US.CP1252", "x\x81y");
#endif
  chdir ("/"); rmdir (dir);
  return bad;
}
