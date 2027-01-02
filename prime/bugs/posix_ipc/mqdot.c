/* mq_open ("/.") and mq_open ("/..") must fail.  The names mean directories,
   for which build_fh_name () makes an fhandler of another class. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <mqueue.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

int
main (void)
{
  static const char *names[] = { "/.", "/.." }, *dirs[] = { "/dev/mqueue", "/dev" };
  setvbuf (stdout, NULL, _IONBF, 0);
  /* This only happens the first time.  So make a new directory. */
  rmdir ("/dev/mqueue");
  mkdir ("/dev/mqueue", 0700);
  chmod ("/dev/mqueue", 01777);
  for (int i = 0; i < 2; i++)
    {
      int status;
      struct stat st0, st;
      stat (dirs[i], &st0);
      pid_t pid = fork ();
      if (!pid)
	{
	  struct mq_attr a;
	  errno = 0;
	  mqd_t m = mq_open (names[i], O_CREAT | O_RDWR, 0600, NULL);
	  int e = errno;
	  printf ("%s: mq_open(\"%s\", O_CREAT) returned %d (%s), expected -1 (EACCES)\n",
		  m == (mqd_t) -1 && e == EACCES ? "ok" : "BUG", names[i], (int) m, strerror (e));
	  if (m != (mqd_t) -1)
	    {
	      int r = mq_getattr (m, &a);
	      printf ("  mq_getattr() of it returned %d (%s)\n", r, strerror (errno));
	    }
	  _exit (0);
	}
      waitpid (pid, &status, 0);
      if (status)
	printf ("BUG: mq_open(\"%s\") ended the process with status %#x\n", names[i], status);
      stat (dirs[i], &st);
      printf ("%s: before, %s had mode %04o, and now %04o, expected no change\n",
	      st.st_mode != st0.st_mode ? "BUG" : "ok", dirs[i], st0.st_mode & 07777, st.st_mode & 07777);
      if (st.st_mode != st0.st_mode)
	chmod (dirs[i], st0.st_mode & 07777);
    }
  return 0;
}
