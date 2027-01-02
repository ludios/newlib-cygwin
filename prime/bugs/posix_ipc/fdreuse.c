/* A named semaphore keeps its descriptor open.  If the program closes all
   descriptors, as daemons do, and opens another file, exit() or sem_close ()
   writes 24 bytes to the start of that file. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <fcntl.h>
#include <semaphore.h>
#include <unistd.h>
#include <sys/wait.h>

#define TEXT "0123456789abcdefghijklmnopqrstuvwxyz"

static void
test (const char *file, int close_sem)
{
  char buf[100] = "";
  unlink (file);
  sem_unlink ("/wb-fdreuse");
  pid_t pid = fork ();
  if (!pid)
    {
      sem_t *sem = sem_open ("/wb-fdreuse", O_CREAT, 0600, 1);
      if (sem == SEM_FAILED)
	_exit (1);
      for (int i = 3; i < 64; i++)
	close (i);
      int fd = open (file, O_CREAT | O_TRUNC | O_RDWR, 0600);
      write (fd, TEXT, strlen (TEXT));
      if (close_sem)
	{
	  int r = sem_close (sem);
	  printf ("  sem_close: %d, then write to the file: %zd\n", r, write (fd, "", 0));
	}
      exit (0);
    }
  waitpid (pid, NULL, 0);
  int fd = open (file, O_RDONLY);
  ssize_t n = read (fd, buf, sizeof buf);
  close (fd);
  int bad = n != strlen (TEXT) || memcmp (buf, TEXT, n);
  printf ("%s: after %s, the file contains \"", bad ? "BUG" : "ok",
	  close_sem ? "sem_close()" : "exit()");
  for (int i = 0; i < n; i++)
    printf (buf[i] >= ' ' && buf[i] <= '~' ? "%c" : "\\x%02x", buf[i] & 255);
  printf ("\", expected \"%s\"\n", TEXT);
  unlink (file);
  sem_unlink ("/wb-fdreuse");
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  test ("fdreuse.tmp", 0);
  test ("fdreuse.tmp", 1);
  return 0;
}
