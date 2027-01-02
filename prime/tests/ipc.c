/* ipc.c: POSIX semaphores with names, shared memory and message queues */

#include "test.h"
#include <mqueue.h>
#include <sched.h>
#include <semaphore.h>
#include <sys/mman.h>
#include <sys/resource.h>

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

/*** What named semaphores do with their file ***/

static sem_t *
open_semaphore (int flags, int value)
{
  sem_t *semaphore = sem_open (NAME, flags, 0600, value);
  CHECK (semaphore != SEM_FAILED);
  return semaphore;
}

static int
get_value (sem_t *semaphore)
{
  int value;
  CHECK (sem_getvalue (semaphore, &value) == 0);
  return value;
}

static const char text[] = "0123456789abcdefghijklmnopqrstuvwxyz";

/* Use a semaphore, and close all descriptors, as daemons do. */
static void
use_semaphore (void *closes)
{
  sem_t *semaphore = open_semaphore (O_CREAT, 1);
  for (int fd = 3; fd < 50; fd++)
    {
      close (fd);
    }
  int fd = open ("file", O_RDWR | O_CREAT | O_TRUNC, 0600);
  CHECK (write (fd, text, sizeof text) == sizeof text);
  CHECK (sem_post (semaphore) == 0);
  if (closes)
    {
      CHECK (sem_close (semaphore) == 0);
      CHECK (write (fd, text, sizeof text) == sizeof text);
    }
  exit (0);
}

FIX (semaphore_descriptor, 20, "closing a semaphore doesn't touch other files")
{
  for (int closes = 0; closes < 2; closes++)
    {
      char data[sizeof text];
      sem_unlink (NAME);
      CHECK (succeeds (start_child (use_semaphore, closes ? &closes : NULL)));
      int fd = open ("file", O_RDONLY);
      CHECK (read (fd, data, sizeof data) == sizeof data);
      CHECK (strcmp (data, text) == 0);
      /* Nobody has it open anymore, but its value is still there. */
      CHECK (get_value (open_semaphore (0, 0)) == 2);
    }
  CHECK (sem_unlink (NAME) == 0);
}

TEST (deleted_semaphore, 20, "closing a deleted semaphore doesn't change others")
{
  sem_unlink (NAME);
  sem_t *old = open_semaphore (O_CREAT | O_EXCL, 5);
  CHECK (sem_unlink (NAME) == 0);
  CHECK (sem_close (open_semaphore (O_CREAT | O_EXCL, 7)) == 0);
  CHECK (sem_post (old) == 0 && get_value (old) == 6 && sem_close (old) == 0);

  old = open_semaphore (0, 0);
  CHECK (get_value (old) == 7 && sem_unlink (NAME) == 0);
  int fifo = mkfifo (SEM_FILE, 0600);
  CHECK (fifo == 0 && sem_close (old) == 0 && unlink (SEM_FILE) == 0);
}

FIX (opened_twice, 20, "a semaphore opened twice is there until both close it")
{
  sem_unlink (NAME);
  sem_t *first = open_semaphore (O_CREAT, 1);
  sem_t *second = open_semaphore (0, 0);
  CHECK (first == second);
  CHECK (sem_close (first) == 0);
  CHECK (sem_wait (second) == 0 && get_value (second) == 0);
  CHECK (sem_post (second) == 0 && sem_post (second) == 0);
  CHECK (sem_close (second) == 0);
  CHECK (get_value (open_semaphore (0, 0)) == 2 && sem_unlink (NAME) == 0);
}

FIX (semaphore_fifo, 20, "sem_open() fails if its file is a FIFO")
{
  sem_unlink (NAME);
  CHECK (mkfifo (SEM_FILE, 0600) == 0);
  sem_t *semaphore = sem_open (NAME, 0);
  CHECK (unlink (SEM_FILE) == 0);
  CHECK (semaphore == SEM_FAILED);
}

TEST (close_without_descriptor, 20, "sem_close() doesn't lose the value")
{
  int fds[4000], count = 0;
  struct rlimit limit = { 100, 100 };
  CHECK (setrlimit (RLIMIT_NOFILE, &limit) == 0);
  sem_unlink (NAME);
  sem_t *semaphore = open_semaphore (O_CREAT, 1);
  CHECK (sem_post (semaphore) == 0);
  while (count < 4000 && (fds[count] = dup (0)) >= 0)
    {
      count++;
    }
  CHECK (count > 0 && errno == EMFILE);
  int result = sem_close (semaphore), error = errno;
  while (count > 0)
    {
      CHECK (close (fds[--count]) == 0);
    }
  /* On Cygwin, it has to open the file, so it can fail, but not silently. */
  CHECK (result == 0 || (error == EMFILE && sem_close (semaphore) == 0));
  CHECK (get_value (open_semaphore (0, 0)) == 2 && sem_unlink (NAME) == 0);
}

enum { PROCESSES = 4, ROUNDS = 300 };

#ifdef __CYGWIN__
FIX (semaphore_text_mode, 20, "sem_open() doesn't open its file in text mode")
{
  extern int _fmode;
  _fmode = O_TEXT;
  /* It would change 10 and 26. */
  for (int value = 0; value < 30; value++)
    {
      sem_unlink (NAME);
      CHECK (sem_close (open_semaphore (O_CREAT | O_EXCL, value)) == 0);
      sem_t *semaphore = open_semaphore (0, 0);
      CHECK (get_value (semaphore) == value && sem_close (semaphore) == 0);
    }
}
#endif

/* Wait until all processes have called this as often as this one. */
static void
meet (int *calls)
{
  static int mine;
  mine++;
  __atomic_add_fetch (calls, 1, __ATOMIC_SEQ_CST);
  while (__atomic_load_n (calls, __ATOMIC_SEQ_CST) < mine * PROCESSES)
    {
      sched_yield ();
    }
}

static bool posts;

static void
close_together (void *calls)
{
  for (int i = 0; i < ROUNDS; i++)
    {
      sem_t *semaphore = open_semaphore (0, 0);
      meet (calls);
      spin_ms (rand () % 20 / 1e3);
      CHECK (!posts || sem_post (semaphore) == 0);
      CHECK (sem_close (semaphore) == 0);
      meet (calls);
      if (posts)
	{
	  semaphore = open_semaphore (0, 0);
	  CHECK (get_value (semaphore) == i + 1 && sem_close (semaphore) == 0);
	}
      meet (calls);
    }
}

FIX (last_value, 30, "if all close a semaphore at once, its last value stays")
{
  int *calls = mmap (NULL, sizeof *calls, PROT_READ | PROT_WRITE,
		     MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  CHECK (calls != MAP_FAILED);
  sem_unlink (NAME);
  CHECK (sem_close (open_semaphore (O_CREAT | O_EXCL, 0)) == 0);
  for (int i = 1; i < PROCESSES; i++)
    {
      srand (i);
      start_child (close_together, calls);
    }
  posts = true;
  close_together (calls);
  CHECK (sem_unlink (NAME) == 0);
}
