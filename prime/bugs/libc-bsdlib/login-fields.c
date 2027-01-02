/* login() sets ut_type, ut_pid and ut_line itself, says its manual page
   (login(3) of Linux).  */
#include "ut.h"
#include <pty.h>
#include <sys/mman.h>
#include <sys/wait.h>

int
main (void)
{
  struct utmp u;
  char got[200], want[200];
  int fd, m;
  char *tty = mmap (NULL, 4096, PROT_READ | PROT_WRITE,
		    MAP_SHARED | MAP_ANONYMOUS, -1, 0);

  fresh ();
  pid_t pid = forkpty (&m, NULL, NULL, NULL);
  if (pid == 0)
    {
      memset (&u, 0, sizeof u);
      strcpy (u.ut_user, "alice");
      strcpy (u.ut_host, "example");
      u.ut_time = time (NULL);
      strcpy (tty, ttyname (0) + strlen ("/dev/"));
      login (&u);
      _exit (0);
    }
  waitpid (pid, NULL, 0);
  fd = open (WTMP, O_RDONLY);
  memset (&u, 0, sizeof u);
  read (fd, &u, sizeof u);
  sprintf (got, "type %d, pid %d, line %.16s", u.ut_type, u.ut_pid, u.ut_line);
  sprintf (want, "type 7, pid %d, line %s", pid, tty);
  result (strcmp (got, want), "wtmp after login()", got, want);
  return 0;
}
