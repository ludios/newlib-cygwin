/* ipc.c: POSIX semaphores with names, shared memory and message queues */

#include "test.h"
#include <mqueue.h>
#include <semaphore.h>
#include <sys/mman.h>

/* The name of each object, and the file that it is */
#define NAME "/prime-test"
#define SHM_FILE "/dev/shm/prime-test"
#define SEM_FILE "/dev/shm/sem.prime-test"

/*** Message queues ***/

FIX (queue_access, 20, "a queue opened for reading can't send, and vice versa")
{
  struct mq_attr attributes = { .mq_maxmsg = 2, .mq_msgsize = 10 };
  struct timespec past = { 0 };
  char data[10];
  mq_unlink (NAME);
  mqd_t both = mq_open (NAME, O_RDWR | O_CREAT | O_EXCL, 0600, &attributes);
  mqd_t reader = mq_open (NAME, O_RDONLY | O_NONBLOCK);
  mqd_t writer = mq_open (NAME, O_WRONLY);
  CHECK (both != (mqd_t) -1 && reader != (mqd_t) -1 && writer != (mqd_t) -1);
  CHECK (mq_unlink (NAME) == 0);

  CHECK (mq_send (reader, "x", 1, 0) == -1 && errno == EBADF);
  CHECK (mq_receive (reader, data, sizeof data, NULL) == -1 && errno == EAGAIN);
  CHECK (mq_send (writer, "abc", 3, 0) == 0);
  CHECK (mq_receive (writer, data, sizeof data, NULL) == -1 && errno == EBADF);
  CHECK (mq_timedreceive (writer, data, sizeof data, NULL, &past) == -1
	 && errno == EBADF);
  CHECK (mq_receive (reader, data, sizeof data, NULL) == 3);
  CHECK (mq_send (both, "de", 2, 0) == 0);
  CHECK (mq_receive (both, data, sizeof data, NULL) == 2);
}

/*** Who else can open or change the files ***/

/* Everybody can create symlinks in /dev/shm. */
FIX (symlinks, 10, "shm_open() and sem_open() don't follow symlinks")
{
  char target[PATH_MAX];
  struct stat s;
  CHECK (getcwd (target, sizeof target - 5) && strcat (target, "/file"));
  int fd = open (target, O_RDWR | O_CREAT, 0600);
  CHECK (write (fd, "important", 9) == 9);

  shm_unlink (NAME);
  CHECK (symlink (target, SHM_FILE) == 0);
  int shm = shm_open (NAME, O_RDWR | O_CREAT | O_TRUNC, 0600);
  int error = errno;
  CHECK (unlink (SHM_FILE) == 0);
  CHECK (shm == -1 && error == ELOOP);
  CHECK (fstat (fd, &s) == 0 && s.st_size == 9);

  sem_unlink (NAME);
  CHECK (symlink (target, SEM_FILE) == 0);
  for (int exists = 1; exists >= 0; exists--)
    {
      sem_t *old = sem_open (NAME, 0);
      int old_error = errno;
      /* With an official DLL, this runs forever if the file doesn't exist. */
      sem_t *new = sem_open (NAME, O_CREAT, 0600, 1);
      error = errno;
      CHECK (!exists || unlink (target) == 0);
      CHECK (exists || unlink (SEM_FILE) == 0);
      CHECK (old == SEM_FAILED && old_error == ELOOP);
      CHECK (new == SEM_FAILED && error == ELOOP);
    }
}

/* Return the permissions of a file, and delete it. */
static int
take_permissions (const char *path)
{
  struct stat s;
  CHECK (stat (path, &s) == 0 && unlink (path) == 0);
  return s.st_mode & 07777;
}

FIX (semaphore_umask, 20, "sem_open() and shm_open() apply the umask")
{
  sem_unlink (NAME);
  shm_unlink (NAME);
  umask (027);
  CHECK (sem_open (NAME, O_CREAT | O_EXCL, 0666, 1) != SEM_FAILED);
  CHECK (take_permissions (SEM_FILE) == 0640);
  CHECK (shm_open (NAME, O_CREAT | O_EXCL | O_RDWR, 0666) >= 0);
  CHECK (take_permissions (SHM_FILE) == 0640);
  umask (0);
  CHECK (sem_open (NAME, O_CREAT | O_EXCL, 0666, 1) != SEM_FAILED);
  CHECK (take_permissions (SEM_FILE) == 0666);
}
