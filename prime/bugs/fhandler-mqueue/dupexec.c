/* After fork() or exec(), a descriptor made with dup() no longer works. */
#include "common.h"
static int use (int call, int fd)
{
  char b[100] = "";
  struct mq_attr a = { 0 };
  int n, good;
  errno = 0;
  if (call == 0)
    {
      n = read (fd, b, 15);
      good = n == 15 && !strncmp (b, "QSIZE:3", 7);
      printf ("   read() = %d, \"%s\", %s\n", n, b, strerror (errno));
    }
  else
    {
      n = mq_getattr (fd, &a);
      good = n == 0 && a.mq_curmsgs == 1;
      printf ("   mq_getattr() = %d, %s, messages: %ld\n", n, strerror (errno), a.mq_curmsgs);
    }
  return !good;
}
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    _exit (use (atoi (argv[1]), atoi (argv[2])));
  mqd_t m = make ("/dupexec", 4, 64, 0);
  mq_send (m, "abc", 3, 0);
  int d = dup (m);
  for (int i = 0; i < 4; i++)
    {
      pid_t pid = fork ();
      if (!pid && i < 2)
	_exit (use (i % 2, d));
      else if (!pid)
	{
	  char call[20], fd[20];
	  sprintf (call, "%d", i % 2);
	  /* dup() again, as i < 2 shows that d is broken. */
	  sprintf (fd, "%d", dup (mq_open ("/dupexec", O_RDWR)));
	  execl (argv[0], argv[0], call, fd, NULL);
	}
      int st = reap (pid, 5);
      printf ("%s: %s after dup() and %s: %s, expected success\n", st ? "BUG" : "ok",
	      i % 2 ? "mq_getattr()" : "read()", i < 2 ? "fork()" : "exec()",
	      st == -1 ? "hangs" : st == 0x100 ? "fails" : st ? "crashes" : "success");
    }
  mq_unlink ("/dupexec");
}
