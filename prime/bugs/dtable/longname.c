/* A Windows program passes a file as stdin whose name has 100 Chinese characters, i.e. 300 bytes in UTF-8.
   Usage: longname [TEST], with a test of "tests" below */
#include "start.h"
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>

static const char *tests[] = { "read", "fstat", "dup", "fork", "exec", "proc", "lseek", "cat", NULL };
int main (int c, char **v)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (c > 2)
    {
      struct rlimit l = { RLIM_INFINITY, RLIM_INFINITY }; setrlimit (RLIMIT_CORE, &l);
      char b[10]; struct stat st; int r = 0;
      switch (v[2][0] == 'f' ? v[2][1] : v[2][0])
	{
	case 'r': r = read (0, b, 5) == 5; break;
	case 's': r = fstat (0, &st) == 0 && st.st_size == 5; break;
	case 'd': r = dup (0); r = read (r, b, 5) == 5; break;
	case 'o': if (!fork ()) _exit (read (0, b, 5) != 5); wait (&r); r = !r; break;
	case 'e': execl ("./longname", "longname", "child", "read", NULL); break;
	case 'p': r = readlink ("/proc/self/fd/0", b, 5); r = r > 0; break;
	case 'l': r = lseek (0, 1, SEEK_SET) == 1; break;
	case 'c': execl ("/bin/cat", "cat", NULL); break;
	}
      return r ? 0 : errno ?: 99;
    }
  int count = 100;
  WCHAR name[300];
  for (int i = 0; i < count; i++) name[i] = 0x6f22;
  name[count] = 0;
  for (int i = 0; tests[i]; i++)
    {
      if (c > 1 && strcmp (v[1], tests[i])) continue;
      HANDLE h = CreateFileW (name, GENERIC_READ | GENERIC_WRITE | DELETE, 7, &sa, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, NULL);
      DWORD n;
      WriteFile (h, "hello", 5, &n, NULL);
      SetFilePointer (h, 0, NULL, FILE_BEGIN);
      char args[20]; sprintf (args, "child %s", tests[i]);
      int e = start (args, h, GetStdHandle (STD_OUTPUT_HANDLE), GetStdHandle (STD_ERROR_HANDLE));
      CloseHandle (h);
      printf ("%s: %s: exit status %x, expected 0\n", e ? "BUG" : "ok", tests[i], e);
    }
  return 0;
}
