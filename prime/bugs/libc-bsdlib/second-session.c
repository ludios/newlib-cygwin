/* Two sessions, one after the other, on the same pty, while another process
   has its slave open: login_tty() of the second one must put it into the
   foreground, as on Linux.  */
#include <errno.h>
#include <fcntl.h>
#include <pty.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#include <utmp.h>

struct result { int login, pid, pgrp, n, err; } *r;

int
main (void)
{
  int m, s;
  char name[64], buf[64];
  setvbuf (stdout, NULL, _IONBF, 0);
  r = mmap (NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  openpty (&m, &s, name, NULL, NULL);
  for (int i = 0; i < 2; i++)
    {
      pid_t pid = fork ();
      if (pid == 0)
	{
	  alarm (10);
	  close (m);
	  close (s);
	  r[i].pid = getpid ();
	  r[i].login = login_tty (open (name, O_RDWR | O_NOCTTY));
	  r[i].pgrp = tcgetpgrp (0);
	  r[i].n = read (0, buf, sizeof buf);
	  r[i].err = errno;
	  _exit (0);
	}
      usleep (500000);
      write (m, "hello\n", 6);
      waitpid (pid, NULL, 0);
    }
  for (int i = 0; i < 2; i++)
    {
      int bad = r[i].pgrp != r[i].pid || r[i].n != 6;
      printf ("%s session %d: login_tty() %d, tcgetpgrp() %d, read() %d (%s); "
	      "expected 0, %d (the process itself), 6\n", bad ? "BUG" : "ok",
	      i + 1, r[i].login, r[i].pgrp, r[i].n,
	      r[i].n < 0 ? strerror (r[i].err) : "no error", r[i].pid);
    }
  return 0;
}
