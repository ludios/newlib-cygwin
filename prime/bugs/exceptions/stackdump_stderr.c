/* cygwin_stackdump() leaves a closed handle as the standard error of Windows.
   The next file gets its value, and then Cygwin's messages. */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/cygwin.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#include <windows.h>

extern long _get_osfhandle (int);
extern void cygwin_stackdump (void);

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct rlimit r = { 1000, 1000 };
  char text[300] = "";
  setrlimit (RLIMIT_CORE, &r);
  cygwin_stackdump ();
  HANDLE h = GetStdHandle (STD_ERROR_HANDLE);
  int fd = -1;
  for (int i = 0; i < 30; i++)
    {
      fd = open ("user-data", O_RDWR | O_CREAT | O_TRUNC, 0600);
      if ((HANDLE) _get_osfhandle (fd) == h)
	break;
    }
  if ((HANDLE) _get_osfhandle (fd) != h)
    {
      printf ("ok: the standard error is another handle\n");
      return 0;
    }
  write (fd, "data", 4);
  pid_t pid = fork ();
  if (!pid)
    ExitProcess (0xC0000135);	/* STATUS_DLL_NOT_FOUND */
  waitpid (pid, NULL, 0);
  lseek (fd, 0, SEEK_SET);
  read (fd, text, sizeof text - 1);
  printf ("%s: the program's file has the handle of the standard error, and contains '%.70s'\n", strcmp (text, "data") ? "BUG" : "BUG (without effect)", text);
  return 0;
}
