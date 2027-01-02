/* cygserver.c: message queues, semaphores and shared memory of System V, for
   which Cygwin needs cygserver, and what cygserver allows its clients */

#include "test.h"
#include <sys/ipc.h>
#include <sys/mman.h>
#include <sys/msg.h>
#include <sys/sem.h>
#include <sys/shm.h>
#ifdef __CYGWIN__
#include <pwd.h>
#include <sddl.h>
#include <wchar.h>
#include <winternl.h>
#endif

static pid_t server UNUSED;

static bool
server_runs (void)
{
#ifdef __CYGWIN__
  return waitpid (server, NULL, WNOHANG) == 0;
#else
  return true;
#endif
}

/* Start a cygserver, with an option and its value, or NULL.  Wait until it
   accepts requests, because a process that finds none doesn't look again. */
static void
start_server (const char *option UNUSED, const char *value UNUSED)
{
#ifdef __CYGWIN__
  static char log[100000];
  log[0] = 0;
  int fd = open ("log", O_RDWR | O_CREAT | O_TRUNC | O_APPEND, 0600);
  CHECK (fd >= 0 && (server = fork ()) >= 0);
  if (server == 0)
    {
      CHECK (dup2 (fd, 1) == 1 && dup2 (fd, 2) == 2);
      execl ("/usr/sbin/cygserver", "cygserver", "-e", "-Y", option, value,
	     NULL);
      _exit (127);
    }
  while (!strstr (log, "Initialization complete"))
    {
      bool runs = server_runs ();
      ssize_t size = pread (fd, log, sizeof log - 1, 0);
      CHECK (size >= 0);
      log[size] = 0;
      if (strstr (log, "already running"))
	{
	  SKIP ("Another cygserver is running");
	}
      CHECK (runs);
      sleep_ms (5);
    }
  close (fd);
#endif
}

/* A key for what processes share that aren't parent and child */
static key_t
make_key (void)
{
  key_t key = ftok (".", 1);
  CHECK (key != -1);
  return key;
}

/* Return a variable that child processes share. */
static volatile int64_t *
make_shared_variable (void)
{
  void *memory = mmap (NULL, sizeof (int64_t), PROT_READ | PROT_WRITE,
		       MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  CHECK (memory != MAP_FAILED);
  return memory;
}

/* Users with administrator's rights may use everything. */
static void
skip_administrator (void)
{
  gid_t groups[500];
  int count = getgroups (500, groups);
  CHECK (count >= 0);
  bool found = geteuid () == 0;
  for (int i = 0; i < count; i++)
    {
      found = found || groups[i] == 544;
    }
  if (found)
    {
      SKIP ("This user has administrator's rights");
    }
}

/*** Message queues ***/

struct message
{
  long type;
  char text[1000];
};

static int
make_queue (int mode)
{
  int id = msgget (IPC_PRIVATE, mode);
  CHECK (id >= 0);
  return id;
}

FIX (msgrcv_errors, 10, "msgrcv() returns -1 if it fails")
{
  struct message m = { .type = 1 };
  start_server (NULL, NULL);
  int id = make_queue (0600);
  CHECK (msgrcv (id, &m, 100, 0, IPC_NOWAIT) == -1 && errno == ENOMSG);
  CHECK (msgsnd (id, &m, 100, 0) == 0);
  CHECK (msgrcv (id, &m, 99, 0, 0) == -1 && errno == E2BIG);
  CHECK (msgrcv (id, &m, 100, 0, 0) == 100);
  set_alarm (count_signal, 0, 50, 50);
  CHECK (msgrcv (id, &m, 100, 0, 0) == -1 && errno == EINTR);
  stop_alarm ();
  CHECK (msgctl (id, IPC_RMID, NULL) == 0);
  CHECK (msgrcv (id, &m, 100, 0, 0) == -1 && errno == EINVAL);
}

FIX (msgctl_error, 10, "msgctl() returns -1 if it can't store the result")
{
  start_server (NULL, NULL);
  int id = make_queue (0600);
  CHECK (msgctl (id, IPC_STAT, invalid) == -1 && errno == EFAULT);
  CHECK (msgctl (id, IPC_RMID, NULL) == 0);
}

#ifdef __CYGWIN__
static void
kill_server (void *arg UNUSED)
{
  sleep_ms (200);
  CHECK (kill (server, SIGKILL) == 0);
}

FIX (no_answer, 10, "msgrcv() returns -1 if cygserver ends meanwhile")
{
  struct message m;
  start_server (NULL, NULL);
  int id = make_queue (0600);
  pid_t pid = start_child (kill_server, NULL);
  CHECK (msgrcv (id, &m, 100, 0, 0) == -1);
  CHECK (succeeds (pid));
}
#endif

/* Send a message to the queue *arg, and return NULL or the error. */
static void *
send_message (void *arg)
{
  struct message m = { .type = 1 };
  return (void *) (intptr_t) (msgsnd (*(int *) arg, &m, 1000, 0) ? errno : 0);
}

/* Make queues, until one gets the place of the queue *arg, which will be
   removed, and return its identifier.  Linux takes other places first. */
static void *
replace_queue (void *arg)
{
  int old = *(int *) arg, id = make_queue (0600);
  for (int i = 0; i < 1000 && (id & 0xffff) != (old & 0xffff); i++)
    {
      CHECK (msgctl (id, IPC_RMID, NULL) == 0);
      id = make_queue (0600);
    }
  return (void *) (intptr_t) id;
}

RARE (removed_queue, 30, "messages that wait don't get into another queue")
{
  struct message m = { .type = 1 };
  start_server (NULL, NULL);
  for (double end = now () + 7000; now () < end;)
    {
      pthread_t senders[12], replacer;
      struct msqid_ds status;
      void *result;
      int id = make_queue (0600);
      while (msgsnd (id, &m, 1000, IPC_NOWAIT) == 0)
	{
	}
      CHECK (errno == EAGAIN);
      for (int i = 0; i < 12; i++)
	{
	  senders[i] = start_thread (send_message, &id);
	}
      sleep_ms (60);
      replacer = start_thread (replace_queue, &id);
      sleep_ms (10);
      CHECK (msgctl (id, IPC_RMID, NULL) == 0);
      for (int i = 0; i < 12; i++)
	{
	  CHECK (pthread_join (senders[i], &result) == 0);
	  CHECK ((intptr_t) result == EIDRM);
	}
      CHECK (pthread_join (replacer, &result) == 0);
      id = (intptr_t) result;
      CHECK (msgctl (id, IPC_STAT, &status) == 0 && status.msg_qnum == 0);
      CHECK (msgctl (id, IPC_RMID, NULL) == 0);
    }
}

/* Call msgctl() for a queue *arg: its identifier, and in the upper half its
   permissions. */
static void
look_at_queue (void *arg)
{
  for (;;)
    {
      struct msqid_ds status;
      int64_t queue = *(volatile int64_t *) arg;
      if (msgctl ((int) queue, IPC_STAT, &status) == 0)
	{
	  CHECK (status.msg_qbytes > 0);
	  CHECK ((status.msg_perm.mode & 0777) == queue >> 32);
	}
    }
}

RARE (stat_queue, 20, "msgctl() doesn't describe another queue")
{
  volatile int64_t *queue = make_shared_variable ();
  pid_t pid[4];
  start_server (NULL, NULL);
  *queue = 0600L << 32 | make_queue (0600);
  for (int i = 0; i < 4; i++)
    {
      pid[i] = start_child (look_at_queue, (void *) queue);
    }
  double end = now () + 5000;
  for (int i = 0; now () < end; i++)
    {
      int64_t mode = 0400 | i % 0200;
      CHECK (msgctl ((int) *queue, IPC_RMID, NULL) == 0);
      *queue = mode << 32 | make_queue (mode);
      if (i % 2)
	{
	  sleep_ms (0.001);
	}
    }
  for (int i = 0; i < 4; i++)
    {
      CHECK (waitpid (pid[i], NULL, WNOHANG) == 0);
    }
  CHECK (msgctl ((int) *queue, IPC_RMID, NULL) == 0);
}

/*** Semaphores ***/

union semun
{
  int val;
  struct semid_ds *buf;
  unsigned short *array;
};

/* Make semaphores, which are 0. */
static int
make_semaphores (int count)
{
  int id = semget (IPC_PRIVATE, count, 0600);
  CHECK (id >= 0);
  return id;
}

/* Call semop() for one semaphore, and return whether that worked. */
static bool
add (int id, int number, int n, int flags)
{
  struct sembuf operation = { number, n, flags };
  return semop (id, &operation, 1) == 0;
}

static int
get (int id, int number, int command)
{
  int value = semctl (id, number, command);
  CHECK (value >= 0);
  return value;
}

/* Wait until the first semaphore has that value, for up to 5 s, because
   cygserver only undoes things some time after a process has ended. */
static bool
becomes (int id, int value)
{
  double end = now () + 5000;
  while (get (id, 0, GETVAL) != value && now () < end)
    {
      sleep_ms (2);
    }
  return get (id, 0, GETVAL) == value;
}

static void
take_semaphore (void *id)
{
  CHECK (add (*(int *) id, 0, -1, 0));
}

FIX (move_semaphores, 20, "who waits for a semaphore still does, if others go")
{
  int id[3];
  pid_t pid[3];
  start_server (NULL, NULL);
  for (int i = 0; i < 3; i++)
    {
      id[i] = make_semaphores (1);
    }
  for (int i = 1; i < 3; i++)
    {
      pid[i] = start_child (take_semaphore, &id[i]);
      while (get (id[i], 0, GETNCNT) == 0)
	{
	  sleep_ms (2);
	}
    }
  CHECK (semctl (id[0], 0, IPC_RMID) == 0);
  CHECK (add (id[1], 0, 1, 0) && succeeds (pid[1]));
  CHECK (get (id[1], 0, GETNCNT) == 0 && get (id[2], 0, GETNCNT) == 1);
  CHECK (add (id[2], 0, 1, 0) && succeeds (pid[2]));
  CHECK (semctl (id[1], 0, IPC_RMID) == 0 && semctl (id[2], 0, IPC_RMID) == 0);
}

/* Make, use and remove semaphores of our own. */
static void
use_semaphores (void *end)
{
  unsigned short values[5], result[5];
  while (now () < *(double *) end)
    {
      int id = make_semaphores (5);
      for (int i = 0; i < 5; i++)
	{
	  values[i] = getpid () % 1000 + i;
	}
      CHECK (semctl (id, 0, SETALL, (union semun) { .array = values }) == 0);
      for (int i = 0; i < 5; i++)
	{
	  CHECK (add (id, i, 1, 0));
	  values[i]++;
	}
      CHECK (semctl (id, 0, GETALL, (union semun) { .array = result }) == 0);
      CHECK (memcmp (values, result, sizeof values) == 0);
      CHECK (semctl (id, 0, IPC_RMID) == 0);
    }
}

FIX (set_too_much, 10, "semctl(SETALL) changes nothing if a value is too large")
{
  unsigned short values[2] = { 1, 2 }, large[2] = { 3, 40000 };
  start_server (NULL, NULL);
  int id = make_semaphores (2);
  CHECK (semctl (id, 0, SETALL, (union semun) { .array = values }) == 0);
  CHECK (semctl (id, 0, SETALL, (union semun) { .array = large }) == -1);
  CHECK (errno == ERANGE);
  CHECK (semctl (id, 0, GETVAL) == 1 && semctl (id, 1, GETVAL) == 2);
}

RARE (remove_semaphores, 20, "removing semaphores doesn't change others")
{
  pid_t pid[6];
  double end = now () + 5000;
  start_server (NULL, NULL);
  for (int i = 0; i < 6; i++)
    {
      pid[i] = start_child (use_semaphores, &end);
    }
  for (int i = 0; i < 6; i++)
    {
      CHECK (succeeds (pid[i]));
    }
}

/* Read semaphores before they exist. */
static void
get_early (void *id)
{
  unsigned short values[60];
  for (;;)
    {
      semctl (*(volatile int64_t *) id, 0, GETALL,
	      (union semun) { .array = values });
    }
}

RARE (get_semaphores, 10, "semctl(GETALL) copes with a set that has just grown")
{
  volatile int64_t *next = make_shared_variable ();
  start_server (NULL, NULL);
  for (int i = 0; i < 8; i++)
    {
      start_child (get_early, (void *) next);
    }
  for (double end = now () + 3000; now () < end;)
    {
      /* On Cygwin, the next set gets the same place. */
      int id = make_semaphores (1);
      *next = id + 0x10000;
      CHECK (semctl (id, 0, IPC_RMID) == 0);
      id = make_semaphores (60);
      CHECK (semctl (id, 0, IPC_RMID) == 0);
    }
  CHECK (server_runs ());
}

static void *
get_all (void *id)
{
  unsigned short values[2];
  for (;;)
    {
      CHECK (semctl (*(int *) id, 0, GETALL,
		     (union semun) { .array = values }) == 0);
    }
  return NULL;
}

/* Try to take two semaphores at once, of which one is never free. */
static void
take_both (void *id)
{
  struct sembuf both[] = { { 0, -1, IPC_NOWAIT }, { 1, -1, IPC_NOWAIT } };
  start_thread (get_all, id);
  start_thread (get_all, id);
  for (;;)
    {
      CHECK (semop (*(int *) id, both, 2) == -1 && errno == EAGAIN);
    }
}

RARE (two_threads, 20, "a thread doesn't release the lock of another one")
{
  /* The output for -d makes cygserver slower, and this likelier. */
  start_server ("-d", NULL);
  int id = make_semaphores (2);
  CHECK (add (id, 0, 1, 0));
  pid_t pid = start_child (take_both, &id);
  for (double end = now () + 5000; now () < end;)
    {
      CHECK (add (id, 0, -1, IPC_NOWAIT));
      CHECK (add (id, 0, 1, 0));
    }
  CHECK (kill (pid, SIGKILL) == 0 && waitpid (pid, NULL, 0) == pid);
  CHECK (semctl (id, 0, IPC_RMID) == 0);
}

static void
take_and_exit (void *id)
{
  CHECK (add (*(int *) id, 0, -1, SEM_UNDO));
}

FIX (undo_in_child, 30, "SEM_UNDO works in processes that don't call semget()")
{
  start_server (NULL, NULL);
  int id = make_semaphores (1);
  CHECK (add (id, 0, 1, 0));
  /* More than cygserver can remember at once */
  for (int i = 0; i < 40; i++)
    {
      CHECK (succeeds (start_child (take_and_exit, &id)));
      CHECK (becomes (id, 1));
    }
  CHECK (semctl (id, 0, IPC_RMID) == 0);
}

static double undo_end;

static void
undo_often (void *id)
{
  while (now () < undo_end)
    {
      CHECK (add (*(int *) id, 0, 1, SEM_UNDO));
      CHECK (add (*(int *) id, 0, -1, SEM_UNDO));
    }
}

static void
get_and_take (void *key)
{
  int id = semget (*(key_t *) key, 1, 0600);
  CHECK (id >= 0);
  take_and_exit (&id);
}

RARE (undo_at_exit, 20, "cygserver goes on if processes end during SEM_UNDO")
{
  pid_t pid[3];
  key_t key = make_key ();
  start_server (NULL, NULL);
  int id = semget (key, 1, IPC_CREAT | 0600);
  CHECK (id >= 0 && add (id, 0, 100, 0));
  undo_end = now () + 5000;
  for (int i = 0; i < 3; i++)
    {
      pid[i] = start_child (undo_often, &id);
    }
  while (now () < undo_end)
    {
      CHECK (succeeds (start_child (get_and_take, &key)));
    }
  for (int i = 0; i < 3; i++)
    {
      CHECK (succeeds (pid[i]));
    }
  CHECK (becomes (id, 100));
  CHECK (semctl (id, 0, IPC_RMID) == 0);
}

/*** Shared memory ***/

/* No other section has this size. */
enum { SEGMENT_SIZE = 0x1230000 };

static int
make_segment (key_t key, int mode)
{
  int id = shmget (key, SEGMENT_SIZE, IPC_CREAT | mode);
  CHECK (id >= 0);
  return id;
}

static char *
attach (int id, int flags)
{
  char *memory = shmat (id, NULL, flags);
  CHECK (memory != (void *) -1);
  return memory;
}

static void
remove_segment (int id)
{
  CHECK (shmctl (id, IPC_RMID, NULL) == 0);
}

/* Return how often a segment is attached. */
static int
count_attached (int id)
{
  struct shmid_ds status;
  CHECK (shmctl (id, IPC_STAT, &status) == 0);
  return status.shm_nattch;
}

static void
make_key_segment (void *mode)
{
  make_segment (make_key (), *(int *) mode);
}

/* Let another process make a segment with these permissions, and return its
   identifier. */
static int
make_segment_elsewhere (int mode)
{
  CHECK (succeeds (start_child (make_key_segment, &mode)));
  int id = shmget (make_key (), 0, 0);
  CHECK (id >= 0);
  return id;
}

TEST (shared_memory, 10, "fork() keeps shared memory, and processes detach it")
{
  start_server (NULL, NULL);
  int id = make_segment (IPC_PRIVATE, 0600);
  char *memory = attach (id, 0), *same = attach (id, SHM_RDONLY);
  strcpy (memory, "parent");
  CHECK (strcmp (same, "parent") == 0);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      CHECK (strcmp (same, "parent") == 0);
      CHECK (count_attached (id) == 4);
      CHECK (shmdt (memory) == 0 && shmdt (same) == 0);
      CHECK (count_attached (id) == 2);
      strcpy (attach (id, 0) + SEGMENT_SIZE - 10, "child");
      _exit (0);
    }
  CHECK (succeeds (pid));
  CHECK (strcmp (same + SEGMENT_SIZE - 10, "child") == 0);
  for (double end = now () + 5000; count_attached (id) > 2 && now () < end;)
    {
      sleep_ms (2);
    }
  CHECK (count_attached (id) == 2);
  CHECK (shmdt (memory) == 0 && count_attached (id) == 1);
  /* A removed segment stays as long as it is attached. */
  remove_segment (id);
  CHECK (strcmp (same, "parent") == 0);
  CHECK (shmdt (same) == 0);
  CHECK (shmat (id, NULL, 0) == (void *) -1);
  CHECK (errno == EINVAL || errno == EIDRM);
}

TEST (new_permissions, 10, "shmat() uses the permissions that are valid now")
{
  struct shmid_ds status;
  start_server (NULL, NULL);
  int id = make_segment (IPC_PRIVATE, 0400);
  CHECK (shmctl (id, IPC_STAT, &status) == 0);
  status.shm_perm.mode = 0600;
  CHECK (shmctl (id, IPC_SET, &status) == 0);
  attach (id, 0)[0] = 'x';
  remove_segment (id);
}

FIX (shmdt_error, 10, "shmdt() fails for an address that isn't attached")
{
  start_server (NULL, NULL);
  int id = make_segment (IPC_PRIVATE, 0600);
  char *memory = attach (id, 0);
  CHECK (shmdt (memory + 0x10000) == -1 && errno == EINVAL);
  CHECK (shmdt (memory) == 0);
  CHECK (shmdt (memory) == -1 && errno == EINVAL);
  remove_segment (id);
}

static void
attach_first (void *id)
{
  strcpy (attach (*(int *) id, 0), "child");
}

static void
check_first_byte (void *memory)
{
  CHECK (*(char *) memory == 'x');
}

FIX (attach_at_address, 10, "shmat() uses the address that it is given")
{
  enum { ALIGNMENT = 0x10000 };
  start_server (NULL, NULL);
  int id = make_segment (IPC_PRIVATE, 0600);
  void *memory = mmap (NULL, SEGMENT_SIZE + ALIGNMENT, PROT_READ | PROT_WRITE,
		       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  CHECK (memory != MAP_FAILED);
  char *address = (char *) (((uintptr_t) memory + ALIGNMENT - 1)
			    / ALIGNMENT * ALIGNMENT);
  /* Something else is there. */
  CHECK (shmat (id, address, 0) == (void *) -1 && errno == EINVAL);
  CHECK (munmap (memory, SEGMENT_SIZE + ALIGNMENT) == 0);
  CHECK (shmat (id, address, 0) == address);
  *address = 'x';
  CHECK (succeeds (start_child (check_first_byte, address)));
  CHECK (shmdt (address) == 0);
  CHECK (shmat (id, address + 5, 0) == (void *) -1 && errno == EINVAL);
  CHECK (shmat (id, address + 5, SHM_RND) == address);
  check_first_byte (address);
  CHECK (shmdt (address) == 0);
  remove_segment (id);
}

FIX (attach_in_child, 10, "a child can attach what its parent has only made")
{
  start_server (NULL, NULL);
  int id = make_segment (IPC_PRIVATE, 0600);
  CHECK (succeeds (start_child (attach_first, &id)));
  CHECK (server_runs ());
  CHECK (strcmp (attach (id, 0), "child") == 0);
  remove_segment (id);
}

static pthread_barrier_t barrier;

static void *
attach_often (void *id)
{
  for (int i = 0; i < 300; i++)
    {
      pthread_barrier_wait (&barrier);
      CHECK (shmdt (attach (*(int *) id, 0)) == 0);
    }
  return NULL;
}

static void *
attach_forever (void *id)
{
  for (;;)
    {
      CHECK (shmdt (attach (*(int *) id, 0)) == 0);
    }
}

static void
check_memory (void *memory)
{
  CHECK (strcmp (memory, "parent") == 0);
}

RARE (fork_during_shmdt, 30, "fork() works while threads detach memory")
{
  start_server (NULL, NULL);
  int id = make_segment (IPC_PRIVATE, 0600);
  char *memory = attach (id, 0);
  strcpy (memory, "parent");
  start_thread (attach_forever, &id);
  start_thread (attach_forever, &id);
  for (int i = 0; i < 100; i++)
    {
      CHECK (succeeds (start_child (check_memory, memory)));
    }
  remove_segment (id);
}

FIX (attach_in_threads, 20, "threads can attach memory at the same time")
{
  pthread_t threads[3];
  start_server (NULL, NULL);
  int id = make_segment (IPC_PRIVATE, 0600);
  CHECK (pthread_barrier_init (&barrier, NULL, 3) == 0);
  for (int i = 0; i < 3; i++)
    {
      threads[i] = start_thread (attach_often, &id);
    }
  for (int i = 0; i < 3; i++)
    {
      CHECK (pthread_join (threads[i], NULL) == 0);
    }
  remove_segment (id);
}

FIX (shmat_denied, 10, "shmat() fails at once without permission")
{
  skip_administrator ();
  start_server (NULL, NULL);
  int id = make_segment (IPC_PRIVATE, 0600), other = make_segment_elsewhere (0);
  attach (id, 0);
  CHECK (shmat (other, NULL, SHM_RDONLY) == (void *) -1 && errno == EACCES);
  CHECK (shmat (other, NULL, 0) == (void *) -1 && errno == EACCES);
  remove_segment (other);
  other = make_segment_elsewhere (0400);
  CHECK (shmat (other, NULL, 0) == (void *) -1 && errno == EACCES);
  CHECK (attach (other, SHM_RDONLY)[0] == 0);
  remove_segment (other);
  remove_segment (id);
}

static void
attach_from_pipe (void *fd)
{
  int id;
  CHECK (read (*(int *) fd, &id, sizeof id) == sizeof id);
  attach (id, 0);
}

FIX (attach_removed, 10, "shmat() can attach a removed segment, if configured")
{
#ifdef __CYGWIN__
  int file = open ("conf", O_WRONLY | O_CREAT, 0600);
  CHECK (dprintf (file, "kern.ipc.shm_allow_removed yes\n") > 0);
  close (file);
#endif
  start_server ("-f", "conf");
  int fds[2];
  CHECK (pipe (fds) == 0);
  pid_t pid = start_child (attach_from_pipe, &fds[0]);
  int id = make_segment (IPC_PRIVATE, 0600);
  attach (id, 0);
  remove_segment (id);
  CHECK (write (fds[1], &id, sizeof id) == sizeof id);
  CHECK (succeeds (pid));
}

#ifdef __CYGWIN__
FIX (restart, 20, "fork() keeps shared memory after a restart of cygserver")
{
  start_server (NULL, NULL);
  char *memory = attach (make_segment (IPC_PRIVATE, 0600), 0);
  CHECK (kill (server, SIGKILL) == 0 && waitpid (server, NULL, 0) == server);
  start_server (NULL, NULL);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      memory[0] = 'x';
      _exit (0);
    }
  CHECK (succeeds (pid) && memory[0] == 'x');
  CHECK (server_runs ());
}

NTSTATUS NTAPI NtQuerySection (HANDLE, int, PVOID, SIZE_T, PSIZE_T);

static void
remove_segment_later (void *id)
{
  remove_segment (*(int *) id);
}

FIX (segment_memory, 20, "the memory of a removed segment isn't kept")
{
  struct shmid_ds status;
  int before = 0;
  start_server (NULL, NULL);
  for (int i = 0; i < 12; i++)
    {
      int id = make_segment (IPC_PRIVATE, 0600);
      CHECK (succeeds (start_child (remove_segment_later, &id)));
      CHECK (shmctl (id, IPC_STAT, &status) == -1 && errno == EINVAL);
      before = i == 1 ? count_handles () : before;
    }
  CHECK (count_handles () < before + 5);
}

FIX (exec_handles, 10, "programs don't inherit handles of shared memory")
{
  char c;
  int fds[2];
  start_server (NULL, NULL);
  attach (make_segment (IPC_PRIVATE, 0600), 0);
  make_segment (IPC_PRIVATE, 0600);
  CHECK (pipe (fds) == 0);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      CHECK (dup2 (fds[1], 1) == 1);
      execl ("/bin/sh", "sh", "-c", "echo; sleep 10; echo", NULL);
      _exit (127);
    }
  CHECK (read (fds[0], &c, 1) == 1);
  HANDLE process = OpenProcess (PROCESS_DUP_HANDLE, FALSE,
				cygwin_internal (CW_CYGWIN_PID_TO_WINPID, pid));
  CHECK (process);
  for (uintptr_t i = 4; i < 0x4000; i += 4)
    {
      struct { PVOID base; ULONG attributes; LARGE_INTEGER size; } info;
      HANDLE handle;
      if (DuplicateHandle (process, (HANDLE) i, GetCurrentProcess (), &handle,
			   0, FALSE, DUPLICATE_SAME_ACCESS))
	{
	  CHECK (NtQuerySection (handle, 0, &info, sizeof info, NULL) < 0
		 || info.size.QuadPart != SEGMENT_SIZE);
	  CloseHandle (handle);
	}
    }
}

/*** What cygserver allows ***/

/* How a process describes itself, and a request for shmget(), as in
   cygserver_ipc.h and cygserver_shm.h */
struct process
{
  pid_t pid;
  DWORD winpid;
  uid_t uid;
  gid_t gid;
  int gid_count;
  gid_t *gids;
  bool is_admin;
  void *vmspace;
  HANDLE signal_arrived;
};

struct shmget_request
{
  int operation;
  struct process process;
  char arguments_of_others[48];
  key_t key;
  size_t size;
  int flags;
  struct process parent;
};

/* Return the name of cygserver's pipe, as another computer sees it. */
static const wchar_t *
pipe_name (const wchar_t *computer)
{
  static wchar_t name[80];
  wchar_t installation[20];
  cygwin_internal (CW_GET_INSTKEY, installation);
  swprintf (name, 80, L"\\\\%ls\\pipe\\cygwin-%ls-lpc", computer,
	    installation);
  return name;
}

/* Connect to cygserver on that computer.  Return its pipe, or
   INVALID_HANDLE_VALUE.  cygserver sees as whom this thread acts when it writes,
   and not when it connects. */
static HANDLE
connect_to_server (const wchar_t *computer)
{
  const wchar_t *name = pipe_name (computer);
  HANDLE pipe;
  while ((pipe = CreateFileW (name, GENERIC_READ | GENERIC_WRITE, 0, NULL,
			      OPEN_EXISTING,
			      SECURITY_SQOS_PRESENT | SECURITY_IMPERSONATION
			      | SECURITY_CONTEXT_TRACKING, NULL))
	   == INVALID_HANDLE_VALUE && GetLastError () == ERROR_PIPE_BUSY)
    {
      WaitNamedPipeW (name, 1000);
    }
  return pipe;
}

/* Send cygserver a request of our own, which the DLL wouldn't send.  Store the
   reply if there is one, and return the error.
   code: from request_code_t in cygserver.h */
static int
send_request (int code, const void *request, size_t size, void *reply,
	      size_t reply_size)
{
  struct { size_t size; int code_or_error; } header = { size, code };
  DWORD done;
  HANDLE pipe = connect_to_server (L".");
  CHECK (pipe != INVALID_HANDLE_VALUE);
  CHECK (WriteFile (pipe, &header, sizeof header, &done, NULL));
  CHECK (WriteFile (pipe, request, size, &done, NULL));
  CHECK (ReadFile (pipe, &header, sizeof header, &done, NULL));
  CHECK (header.size <= reply_size);
  CHECK (header.size == 0
	 || (ReadFile (pipe, reply, header.size, &done, NULL)
	     && done == header.size));
  CloseHandle (pipe);
  return header.code_or_error;
}

/* Ask cygserver for an existing segment, as shmget() does, but return the
   handle that it sends. */
static HANDLE
get_segment_handle (key_t key, bool is_admin)
{
  struct shmget_request request
    = { .operation = 3, .process = { .pid = getpid (),
				     .winpid = GetCurrentProcessId (),
				     .is_admin = is_admin }, .key = key };
  struct { intptr_t id; HANDLE handle; } reply;
  CHECK (send_request (6, &request, sizeof request, &reply, sizeof reply) == 0);
  return reply.handle;
}

/* Return whether memory can be mapped with that access, also with a duplicate
   of the handle. */
static bool
can_map (HANDLE handle, DWORD access)
{
  HANDLE duplicate;
  return MapViewOfFile (handle, access, 0, 0, 0)
	 || (DuplicateHandle (GetCurrentProcess (), handle,
			      GetCurrentProcess (), &duplicate, access, FALSE,
			      0)
	     && MapViewOfFile (duplicate, access, 0, 0, 0));
}

FIX (segment_handle, 10, "shmget() only gives the access that a process has")
{
  skip_administrator ();
  start_server (NULL, NULL);
  static const int modes[] = { 0600, 0400, 0200, 0 };
  for (int i = 0; i < 4; i++)
    {
      int id = make_segment (make_key (), modes[i]);
      HANDLE handle = get_segment_handle (make_key (), false);
      CHECK (can_map (handle, FILE_MAP_READ) == (modes[i] >= 0400));
      CHECK (can_map (handle, FILE_MAP_WRITE) == (modes[i] == 0600));
      remove_segment (id);
    }
}

FIX (false_admin, 10, "cygserver finds out itself who is an administrator")
{
  skip_administrator ();
  start_server (NULL, NULL);
  make_segment (make_key (), 0);
  CHECK (!can_map (get_segment_handle (make_key (), true), FILE_MAP_READ));
}

/* A request for a user or a group, as in cygserver_pwdgrp.h */
struct account_request
{
  bool is_group;
  int type;
  union
  {
    SID sid;
    char name[257];
  };
};

FIX (account_requests, 10, "cygserver refuses names and SIDs without an end")
{
  enum { BY_SID, BY_NAME };
  struct account_request request = { .type = BY_NAME };
  const size_t start = offsetof (struct account_request, name);
  const struct passwd *account = getpwuid (18);
  char line[1024] = "";
  CHECK (account);
  strcpy (request.name, account->pw_name);
  const size_t length = strlen (request.name);
  start_server (NULL, NULL);
  CHECK (send_request (8, &request, start + length + 1, line, sizeof line)
	 == 0);
  CHECK (strncmp (line, request.name, length) == 0 && strstr (line, ":18:"));
  CHECK (send_request (8, &request, start + length, line, sizeof line)
	 == EINVAL);
  strcpy (request.name, "-");
  CHECK (send_request (8, &request, start + 2, line, sizeof line) == ENOENT);
  request.type = BY_SID;
  request.sid = (SID) { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { 18 } };
  CHECK (send_request (8, &request, start + 12, line, sizeof line) == 0);
  request.sid.SubAuthorityCount = 2;
  CHECK (send_request (8, &request, start + 12, line, sizeof line) == EINVAL);
}

struct msgrcv_request
{
  int operation;
  struct process process;
  int queue;
  void *message;
  size_t size;
  long type;
  int flags;
};

FIX (handle_of_signal, 10, "cygserver goes on if it can't wait for a handle")
{
  start_server (NULL, NULL);
  int id = make_queue (0600);
  struct message m;
  ssize_t reply;
  struct msgrcv_request request
    = { .operation = 2, .process = { .pid = getpid (),
				     .winpid = GetCurrentProcessId () },
	.queue = id, .message = &m, .size = 100 };
  CHECK (DuplicateHandle (GetCurrentProcess (), GetCurrentProcess (),
			  GetCurrentProcess (), &request.process.signal_arrived,
			  PROCESS_QUERY_LIMITED_INFORMATION, FALSE, 0));
  CHECK (send_request (4, &request, sizeof request, &reply, sizeof reply)
	 == EIDRM);
  CHECK (server_runs () && msgctl (id, IPC_RMID, NULL) == 0);
}

/* What GetCurrentProcessId() reads */
static void
set_winpid (DWORD winpid)
{
  asm volatile ("movl %0, %%gs:0x40" : : "r" (winpid));
}

static struct message secret = { .type = 1 };

static void
keep_secret (void *fd)
{
  strcpy (secret.text, "secret");
  CHECK (write (*(int *) fd, "x", 1) == 1);
  pause ();
}

FIX (other_process, 10, "cygserver doesn't read the memory of other processes")
{
  char c;
  int fds[2];
  start_server (NULL, NULL);
  CHECK (pipe (fds) == 0);
  pid_t pid = start_child (keep_secret, &fds[1]);
  CHECK (read (fds[0], &c, 1) == 1);
  int id = make_queue (0600);
  set_winpid (cygwin_internal (CW_CYGWIN_PID_TO_WINPID, pid));
  int result = msgsnd (id, &secret, 100, 0), error = errno;
  set_winpid (cygwin_internal (CW_CYGWIN_PID_TO_WINPID, getpid ()));
  CHECK (result == -1 && error == EACCES);
  CHECK (msgsnd (id, &secret, 100, 0) == 0);
}

FIX (remote_client, 10, "cygserver refuses requests from the network")
{
  /* They can claim to come from any process.  First try if there are any. */
  HANDLE pipe = CreateNamedPipeW (pipe_name (L"."), PIPE_ACCESS_DUPLEX, 0, 1,
				  0, 0, 0, NULL);
  CHECK (pipe != INVALID_HANDLE_VALUE);
  HANDLE client = connect_to_server (L"localhost");
  if (client == INVALID_HANDLE_VALUE)
    {
      SKIP ("This computer doesn't share pipes");
    }
  CloseHandle (client);
  CloseHandle (pipe);
  start_server (NULL, NULL);
  CHECK (connect_to_server (L"localhost") == INVALID_HANDLE_VALUE
	 && GetLastError () == ERROR_ACCESS_DENIED);
}

/* Let this thread act without the rights of this user and of administrators,
   so that it can only do what others can. */
static void
become_another_user (void)
{
  struct { TOKEN_USER user; char sid[SECURITY_MAX_SID_SIZE]; } user;
  char administrators[SECURITY_MAX_SID_SIZE];
  DWORD size = sizeof administrators;
  HANDLE token, restricted;
  CHECK (OpenProcessToken (GetCurrentProcess (), TOKEN_ALL_ACCESS, &token));
  CHECK (CreateWellKnownSid (WinBuiltinAdministratorsSid, NULL, administrators,
			     &size));
  CHECK (GetTokenInformation (token, TokenUser, &user, sizeof user, &size));
  SID_AND_ATTRIBUTES disable[] = { { user.user.User.Sid, 0 },
				   { administrators, 0 } };
  CHECK (CreateRestrictedToken (token, DISABLE_MAX_PRIVILEGE, 2, disable, 0,
				NULL, 0, NULL, &restricted));
  CHECK (ImpersonateLoggedOnUser (restricted));
}

FIX (second_server, 10, "others can't get the requests to cygserver")
{
  start_server (NULL, NULL);
  become_another_user ();
  CHECK (CreateNamedPipeW (pipe_name (L"."), PIPE_ACCESS_DUPLEX,
			   PIPE_REJECT_REMOTE_CLIENTS,
			   PIPE_UNLIMITED_INSTANCES, 0, 0, 1000, NULL)
	 == INVALID_HANDLE_VALUE && GetLastError () == ERROR_ACCESS_DENIED);
  CHECK (CreateFileW (pipe_name (L"."), WRITE_DAC, 0, NULL, OPEN_EXISTING, 0,
		      NULL) == INVALID_HANDLE_VALUE
	 && GetLastError () == ERROR_ACCESS_DENIED);
  /* But they can use it. */
  make_queue (0600);
}

static void
make_no_queue (void *arg UNUSED)
{
  CHECK (msgget (IPC_PRIVATE, 0600) == -1 && errno == ENOSYS);
}

FIX (false_server, 10, "processes don't trust a cygserver of another user")
{
  /* The owner is "Guests". */
  SECURITY_ATTRIBUTES security = { .nLength = sizeof security };
  CHECK (ConvertStringSecurityDescriptorToSecurityDescriptorA
	   ("O:BGD:(A;;GA;;;WD)", SDDL_REVISION_1,
	    &security.lpSecurityDescriptor, NULL));
  /* If the pipe of the last cygserver still exists, wait until it's gone: a new
     instance would have the same owner. */
  HANDLE pipe;
  while ((pipe = CreateNamedPipeW (pipe_name (L"."),
				   PIPE_ACCESS_DUPLEX
				   | FILE_FLAG_FIRST_PIPE_INSTANCE, 0, 1, 0, 0,
				   0, &security)) == INVALID_HANDLE_VALUE
	 && GetLastError () == ERROR_ACCESS_DENIED)
    {
      sleep_ms (1);
    }
  if (pipe == INVALID_HANDLE_VALUE && GetLastError () == ERROR_INVALID_OWNER)
    {
      SKIP ("Only administrators can make a pipe that belongs to others");
    }
  CHECK (pipe != INVALID_HANDLE_VALUE);
  pid_t pid = start_child (make_no_queue, NULL);
  char c;
  DWORD size;
  CHECK (ConnectNamedPipe (pipe, NULL)
	 || GetLastError () == ERROR_PIPE_CONNECTED
	 || GetLastError () == ERROR_NO_DATA);
  CHECK (!ReadFile (pipe, &c, 1, &size, NULL));
  CHECK (succeeds (pid));
}

FIX (shutdown_request, 20, "only some users can shut cygserver down")
{
  struct { size_t size; int code_or_error; } header = { 0, 2 };
  DWORD done;
  start_server (NULL, NULL);
  HANDLE pipe = connect_to_server (L".");
  CHECK (pipe != INVALID_HANDLE_VALUE);
  CHECK (ImpersonateAnonymousToken (GetCurrentThread ()));
  BOOL sent = WriteFile (pipe, &header, sizeof header, &done, NULL);
  CHECK (RevertToSelf ());
  CHECK (sent && ReadFile (pipe, &header, sizeof header, &done, NULL));
  CHECK (header.code_or_error == EACCES);
  sleep_ms (500);
  CHECK (server_runs ());
  CHECK (system ("/usr/sbin/cygserver -S") == 0);
  CHECK (waitpid (server, NULL, 0) == server);
}

static void
use_queue_and_wait (void *fd)
{
  int id = msgget (make_key (), IPC_CREAT | 0600);
  CHECK (write (*(int *) fd, &id, sizeof id) == sizeof id);
  pause ();
}

FIX (many_processes, 60, "any number of processes can use cygserver at once")
{
  int fds[2], first, id;
  /* This was the default.  Cygserver ignores it now. */
  start_server ("-p", "62");
  CHECK (pipe (fds) == 0);
  for (int i = 0; i < 100; i++)
    {
      start_child (use_queue_and_wait, &fds[1]);
      CHECK (read (fds[0], &id, sizeof id) == sizeof id);
      if (i == 0)
	{
	  first = id;
	}
      CHECK (id != -1 && id == first);
    }
}

static void
get_segment_forever (void *fd)
{
  CHECK (write (*(int *) fd, "x", 1) == 1);
  for (key_t key = make_key ();;)
    {
      CHECK (shmget (key, 0, 0) >= 0);
    }
}

RARE (killed, 30, "cygserver goes on if a process is killed during a request")
{
  char c;
  int fds[2];
  /* The output for -d makes cygserver slower, and this likelier. */
  start_server ("-d", NULL);
  make_segment (make_key (), 0600);
  CHECK (pipe (fds) == 0);
  for (int i = 0; i < 100; i++)
    {
      pid_t pid = start_child (get_segment_forever, &fds[1]);
      CHECK (read (fds[0], &c, 1) == 1);
      spin_ms (i % 10);
      /* Cygwin's SIGKILL would wait for the end of the request. */
      HANDLE process = OpenProcess (PROCESS_TERMINATE, FALSE,
				    cygwin_internal (CW_CYGWIN_PID_TO_WINPID,
						     pid));
      CHECK (process && TerminateProcess (process, 1));
      CloseHandle (process);
      CHECK (waitpid (pid, NULL, 0) == pid);
      CHECK (server_runs ());
    }
}
#endif
