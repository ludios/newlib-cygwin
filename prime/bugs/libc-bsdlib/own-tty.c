/* login_tty() with a terminal that already is the controlling one of this
   session, because open() without O_NOCTTY has made it that.  Linux and
   FreeBSD accept that.  */
#include <errno.h>
#include <fcntl.h>
#include <pty.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <utmp.h>

int
main (void)
{
  int m, s, p[2], r[3] = { 0 };
  char name[64];
  setvbuf (stdout, NULL, _IONBF, 0);
  openpty (&m, &s, name, NULL, NULL);
  close (s);
  pipe (p);
  pid_t pid = fork ();
  if (pid == 0)
    {
      alarm (10);
      setsid ();
      int fd = open (name, O_RDWR);
      errno = 0;
      r[0] = login_tty (fd);
      r[1] = errno;
      r[2] = isatty (0);
      write (p[1], r, sizeof r);
      _exit (0);
    }
  close (p[1]);
  read (p[0], r, sizeof r);
  waitpid (pid, NULL, 0);
  printf ("%s login_tty() after setsid() and open(): %d (%s), stdin is%s a "
	  "terminal; expected 0, stdin is a terminal\n", r[0] ? "BUG" : "ok",
	  r[0], r[0] ? strerror (r[1]) : "no error", r[2] ? "" : " not");
  return 0;
}
