#include <errno.h>
#include <fcntl.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#define RW (PROT_READ | PROT_WRITE)
#define ANON (MAP_PRIVATE | MAP_ANONYMOUS)
#define NORES (MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE)

static size_t page;
static sigjmp_buf env;

static void
handler (int sig)
{
  siglongjmp (env, sig);
}

static void
setup (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  page = sysconf (_SC_PAGESIZE);
  signal (SIGSEGV, handler);
  signal (SIGBUS, handler);
}

/* Returns 0, or the signal that the access causes. */
static int
try_write (volatile char *p)
{
  int sig = sigsetjmp (env, 1);
  if (!sig)
    *p = 1;
  return sig;
}

static int
try_read (volatile char *p)
{
  int sig = sigsetjmp (env, 1);
  if (!sig)
    (void) *p;
  return sig;
}

static void *
map (void *addr, size_t len, int prot, int flags, int fd, off_t off)
{
  void *p = mmap (addr, len, prot, flags, fd, off);
  if (p == MAP_FAILED)
    {
      printf ("mmap() failed: %s\n", strerror (errno));
      exit (2);
    }
  return p;
}

/* Runs F in a child. Returns its wait status, or -1 if it still runs after 5 s. */
static int
in_child (void (*f) (void))
{
  int status;
  pid_t pid = fork ();
  if (pid == 0)
    {
      f ();
      _exit (0);
    }
  for (int i = 0; i < 100; i++)
    {
      if (waitpid (pid, &status, WNOHANG) == pid)
	return status;
      usleep (50000);
    }
  kill (pid, SIGKILL);
  waitpid (pid, &status, 0);
  return -1;
}

static int
temp_file (size_t size)
{
  char name[] = "mm.XXXXXX";
  int fd = mkstemp (name);
  char *buf = malloc (size + 1);
  memset (buf, 'f', size);
  if (fd < 0 || write (fd, buf, size) != (ssize_t) size)
    {
      perror ("temp_file");
      exit (2);
    }
  free (buf);
  unlink (name);
  return fd;
}
