/* cygwin_attach_handle_to_fd() doesn't make the descriptor table larger if the descriptor is
   beyond its end, so it writes to memory that doesn't belong to the table. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/cygwin.h>

int main (int c, char **v)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const int fds[] = { 20, 40, 100, 1000, 3000, 3199, 100000, 100000000 };
  for (int i = 0; i < sizeof fds / sizeof *fds; i++)
    {
      pid_t p = fork ();
      int st;
      if (!p)
	{
	  HANDLE h = CreateFileA ("NUL", GENERIC_READ | GENERIC_WRITE, 3, NULL, OPEN_EXISTING, 0, NULL);
	  int fd = cygwin_attach_handle_to_fd ("/dev/null", fds[i], h, 0, GENERIC_READ | GENERIC_WRITE);
	  int r = fd < 0 ? fd : fcntl (fd, F_GETFD), e = errno;
	  printf ("%s: cygwin_attach_handle_to_fd (\"/dev/null\", %d, ...) returns %d, then fcntl (%d, F_GETFD) returns %d (%s), expected 0\n", fd < 0 || r == 0 ? "ok" : "BUG", fds[i], fd, fd, r, r ? strerror (e) : "success");
	  _exit (0);
	}
      waitpid (p, &st, 0);
      if (st)
	printf ("BUG: cygwin_attach_handle_to_fd (\"/dev/null\", %d, ...) ends the process with signal %d\n", fds[i], st & 127);
    }
  return 0;
}
