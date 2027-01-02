/* A program that is linked with textmode.o, or runs on a text mode mount,
   opens files in text mode by default. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <semaphore.h>
#include <sys/stat.h>
extern int _fmode;
int
main (void)
{
  int bad = 0, value, first = 0;
  setvbuf (stdout, NULL, _IONBF, 0);
  _fmode = O_TEXT;
  for (int i = 0; i < 20; i++)
    {
      sem_unlink ("/wb-textmode");
      sem_t *s = sem_open ("/wb-textmode", O_CREAT, 0600, i);
      struct stat st;
      stat ("/dev/shm/sem.wb-textmode", &st);
      sem_close (s);
      errno = 0;
      s = sem_open ("/wb-textmode", 0);
      if (s == SEM_FAILED)
	printf ("  value %d: size %d: sem_open failed: %s\n", i, (int) st.st_size, strerror (errno)), bad++;
      else
	{
	  sem_getvalue (s, &value);
	  if (value != i)
	    printf ("  value %d: %d\n", i, value), bad++;
	  sem_close (s);
	}
    }
  sem_unlink ("/wb-textmode");
  printf ("%s: with _fmode = O_TEXT, %d of 20 semaphores can't be opened again, expected 0\n", bad ? "BUG" : "ok", bad);
  return 0;
}
