/* sem_open () must apply the umask to the mode. */
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <mqueue.h>
#include <semaphore.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

static void
check (const char *what, const char *path)
{
  struct stat st = { 0 };
  int r = stat (path, &st);
  printf ("%s: umask 077, mode 0666: %s made a file with mode %04o, expected 0600\n",
	  r || (st.st_mode & 07777) != 0600 ? "BUG" : "ok", what, st.st_mode & 07777);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  umask (077);
  sem_unlink ("/wb-umask");
  sem_open ("/wb-umask", O_CREAT | O_EXCL, 0666, 1);
  check ("sem_open()", "/dev/shm/sem.wb-umask");
  sem_unlink ("/wb-umask");
  shm_open ("/wb-umask", O_CREAT | O_RDWR, 0666);
  check ("shm_open()", "/dev/shm/wb-umask");
  shm_unlink ("/wb-umask");
  mq_open ("/wb-umask", O_CREAT | O_RDWR, 0666, NULL);
  check ("mq_open()", "/dev/mqueue/wb-umask");
  mq_unlink ("/wb-umask");
  return 0;
}
