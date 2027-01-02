/* A lone high surrogate, e.g. in a name that a Windows program has cut within an
   emoji: _sys_wcstombs() drops it at the end of a name; in a charset other than
   UTF-8, it also drops the next character, and reads beyond a final null. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <errno.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/cygwin.h>
#include <windows.h>
static void hex (const char *s) { for (; *s; s++) printf (*s > 32 && *s < 127 && *s != '\\' ? "%c" : "\\x%02x", (unsigned char) *s); }
static int bad;
static void test (const char *loc, const wchar_t *name, const char *shown)
{
  setlocale (LC_ALL, loc);
  CloseHandle (CreateFileW (name, GENERIC_WRITE, 7, NULL, CREATE_ALWAYS, 0, NULL));
  DIR *d = opendir ("."); struct dirent *e; struct stat st;
  while ((e = readdir (d)))
    if (e->d_name[0] != '.')
      {
	int ok = !stat (e->d_name, &st); bad |= !ok;
	printf ("%s: %s: file %s: readdir() returned ", ok ? "ok" : "BUG", loc, shown); hex (e->d_name);
	printf (", stat() of that: %s, expected: success\n", ok ? "success" : strerror (errno));
      }
  closedir (d);
  DeleteFileW (name);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char dir[] = "/tmp/lonesurrXXXXXX", buf[300]; mkdtemp (dir); chdir (dir);
  test ("C.UTF-8", L"foo\xd83d", "foo\\xd83d");
  test ("C.UTF-8", L"foo\xd83d" L"bar.txt", "foo\\xd83dbar.txt");
  test ("en_US.ISO-8859-1", L"foo\xd83d" L"bar.txt", "foo\\xd83dbar.txt");
  test ("ja_JP.SJIS", L"foo\xd83d", "foo\\xd83d");
  test ("zh_CN.GB18030", L"foo\xd83d" L"bar.txt", "foo\\xd83dbar.txt");
  setlocale (LC_ALL, "en_US.ISO-8859-1");
  cygwin_conv_path (CCP_WIN_W_TO_POSIX, L"C:\\foo\xd83d\0SECRET", buf, sizeof buf);
  int ok = !strstr (buf, "SECRET"); bad |= !ok;
  printf ("%s: cygwin_conv_path (CCP_WIN_W_TO_POSIX, L\"C:\\\\foo\\xd83d\\0SECRET\") returned ", ok ? "ok" : "BUG"); hex (buf); puts ("");
  chdir ("/"); rmdir (dir);
  return bad;
}
