/* descriptors.h: what descriptors.c, flock.c and mmap.c share */

#define COUNT_OF(array) (sizeof (array) / sizeof *(array))

/* CHECK, but also say in which case it failed. */
#define CHECK_CASE(name, condition) \
  ((condition) ? (void) 0 \
   : (fprintf (stderr, "        in the case \"%s\":\n", name), \
      check_failed (__FILE__, __LINE__, #condition)))

/* Return whether a system call returned -1, with that error. */
static inline bool
fails (int result, int error)
{
  return result == -1 && errno == error;
}

static inline void *
open_and_close (void *unused)
{
  int fd = open ("/dev/null", O_RDWR);
  CHECK (fd >= 0);
  CHECK (close (fd) == 0);
  return unused;
}

/* Check that this thread hasn't left the descriptor table locked. */
static inline void
check_unlocked (void)
{
  CHECK (ends (start_thread (open_and_close, NULL), 10000));
}

#ifndef CLOSE_RANGE_CLOEXEC
/* The Cygwin that the compiler comes with is older than this function. */
#include <dlfcn.h>
#define CLOSE_RANGE_CLOEXEC (1 << 2)

static inline int
close_range (unsigned int first, unsigned int last, int flags)
{
  int (*function) (unsigned int, unsigned int, int)
    = dlsym (RTLD_DEFAULT, "close_range");
  CHECK (function);
  return function (first, last, flags);
}
#endif

enum { CLOSE, DUP2, DUP3, CLOSE_RANGE, WAYS };

/* Close a descriptor directly, or replace it with one of /dev/null first. */
static inline void
drop (int fd, int way)
{
  if (way == DUP2 || way == DUP3)
    {
      int null = open ("/dev/null", O_RDWR);
      CHECK (null >= 0);
      CHECK ((way == DUP2 ? dup2 (null, fd) : dup3 (null, fd, 0)) == fd);
      CHECK (close (null) == 0);
    }
  CHECK (way == CLOSE_RANGE ? close_range (fd, fd, 0) == 0 : close (fd) == 0);
}
