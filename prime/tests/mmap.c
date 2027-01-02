/* mmap.c: mmap(), also while other threads close or replace the descriptor */

#include "test.h"
#include "descriptors.h"
#include <setjmp.h>
#include <sys/mman.h>

/* On Cygwin, this is what a mapping starts and ends at, and memory is protected
   in pieces of that size, too. */
#define PAGE (size_t) sysconf (_SC_PAGESIZE)

/* The second one is executable.  Cygwin's mmap() opens such a file again, while
   it duplicates the handle of others. */
static const char *const names[] = { "data", "program" };

/* Create one of these files, with the pages "aaa...", "bbb..." etc. */
static int
open_file (int pages, bool executable)
{
  int fd = open (names[executable], O_RDWR | O_CREAT | O_TRUNC,
		 executable ? 0700 : 0600);
  char *data = malloc (PAGE);
  CHECK (fd >= 0 && data);
  for (int i = 0; i < pages; i++)
    {
      memset (data, 'a' + i, PAGE);
      CHECK (write (fd, data, PAGE) == (ssize_t) PAGE);
    }
  free (data);
  return fd;
}

/* mmap(), which must work, for some pages */
static char *
map (int pages, int protection, int flags, int fd, int first)
{
  char *memory = mmap (NULL, pages * PAGE, protection, flags, fd,
		       first * PAGE);
  CHECK (memory != MAP_FAILED);
  return memory;
}

/* Return whether a page consists of that character. */
static bool
is_filled (const char *page, char c)
{
  return page[0] == c && memcmp (page, page + 1, PAGE - 1) == 0;
}

static sigjmp_buf fault;

static void
handle_fault (int signal)
{
  siglongjmp (fault, signal);
}

/* Read or write a byte, and return 0, or the signal that this raises. */
static int
touch (char *address, bool writing)
{
  int number = sigsetjmp (fault, 1);
  if (number == 0)
    {
      signal (SIGBUS, handle_fault);
      signal (SIGSEGV, handle_fault);
      char c = *(volatile char *) address;
      if (writing)
	{
	  *(volatile char *) address = c;
	}
    }
  return number;
}

/*** What mappings contain ***/

TEST (shared, 60, "a shared mapping and the file are the same")
{
  for (int executable = 0; executable < 2; executable++)
    {
      int fd = open_file (3, executable);
      char *all = map (3, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0), c;
      char *last = map (1, PROT_READ, MAP_SHARED, fd, 2);
      CHECK (is_filled (all, 'a') && is_filled (all + 2 * PAGE, 'c'));
      CHECK (is_filled (last, 'c'));
      all[2 * PAGE + 5] = 'x';
      CHECK (last[5] == 'x');
      CHECK (msync (all, 3 * PAGE, MS_SYNC) == 0);
      CHECK (pread (fd, &c, 1, 2 * PAGE + 5) == 1 && c == 'x');
      CHECK (pwrite (fd, "y", 1, 7) == 1);
      CHECK (all[7] == 'y');

      /* It doesn't need the descriptor, which can be another file now. */
      CHECK (dup2 (open ("/dev/null", O_RDWR), fd) == fd);
      all[2 * PAGE + 6] = 'z';
      CHECK (last[6] == 'z');
      CHECK (msync (all + PAGE, 2 * PAGE, MS_SYNC) == 0);
      CHECK (munmap (all, 3 * PAGE) == 0 && munmap (last, PAGE) == 0);
      CHECK (msync (all, PAGE, MS_SYNC) == -1 && errno == ENOMEM);
      fd = open (names[executable], O_RDONLY);
      CHECK (pread (fd, &c, 1, 2 * PAGE + 6) == 1 && c == 'z');
    }
}

TEST (private, 60, "changes of a private mapping don't get into the file")
{
  for (int executable = 0; executable < 2; executable++)
    {
      char c;
      CHECK (close (open_file (2, executable)) == 0);
      int fd = open (names[executable], O_RDONLY);
      char *memory = map (2, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd, 0);
      char *other = map (2, PROT_READ, MAP_PRIVATE, fd, 0);
      memset (memory + PAGE, 'x', PAGE);
      CHECK (is_filled (memory, 'a') && is_filled (memory + PAGE, 'x'));
      CHECK (is_filled (other + PAGE, 'b'));
      CHECK (pread (fd, &c, 1, PAGE) == 1 && c == 'b');
      CHECK (munmap (memory, 2 * PAGE) == 0 && munmap (other, 2 * PAGE) == 0);
    }
}

static void
change_mappings (void *mappings)
{
  char *shared = ((char **) mappings)[0], *private = ((char **) mappings)[1];
  char *anonymous = ((char **) mappings)[2];
  CHECK (is_filled (shared, 'x') && is_filled (private, 'y'));
  CHECK (is_filled (anonymous, 'z'));
  CHECK (is_filled (shared + PAGE, 'b') && is_filled (private + PAGE, 'b'));
  memset (shared, 'X', PAGE);
  memset (private, 'Y', PAGE);
  memset (anonymous, 'Z', PAGE);
  CHECK (munmap (shared, 2 * PAGE) == 0);
}

/* The number of the descriptor refers to something else when it forks. */
TEST (after_fork, 60, "a child shares the shared mappings, but not the others")
{
  for (int executable = 0; executable < 2; executable++)
    {
      int fd = open_file (2, executable);
      int protection = PROT_READ | PROT_WRITE;
      char *mappings[] = {
	map (2, protection, MAP_SHARED, fd, 0),
	map (2, protection, MAP_PRIVATE, fd, 0),
	map (1, protection, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0) };
      CHECK (dup2 (open ("/dev/null", O_RDWR), fd) == fd);
      for (int i = 0; i < 3; i++)
	{
	  memset (mappings[i], 'x' + i, PAGE);
	}
      CHECK (succeeds (start_child (change_mappings, mappings)));
      CHECK (is_filled (mappings[0], 'X') && is_filled (mappings[1], 'y'));
      CHECK (is_filled (mappings[2], 'z'));
      CHECK (munmap (mappings[0], 2 * PAGE) == 0);
      CHECK (munmap (mappings[1], 2 * PAGE) == 0);
    }
}

/* If a mapping starts there, Cygwin uses an anonymous one instead. */
FIX (behind_the_end, 60, "mappings behind the end of a file don't harm others")
{
  for (int executable = 0; executable < 2; executable++)
    {
      int fd = open_file (1, executable);
      for (int i = 0; i < 50; i++)
	{
	  char *behind = map (1, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 5);
	  CHECK (touch (behind, false) == SIGBUS);
	  char *anonymous = map (2, PROT_READ | PROT_WRITE,
				 MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	  CHECK (is_filled (anonymous, 0) && is_filled (anonymous + PAGE, 0));
	  memset (anonymous, 'x', 2 * PAGE);
	  char *file = map (1, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	  CHECK (is_filled (file, 'a'));
	  CHECK (munmap (behind, PAGE) == 0 && munmap (file, PAGE) == 0);
	  CHECK (is_filled (anonymous, 'x'));
	  CHECK (i % 2 || munmap (anonymous, 2 * PAGE) == 0);
	}
      struct stat s;
      CHECK (fstat (fd, &s) == 0 && s.st_size == (off_t) PAGE);
    }
}

TEST (last_piece, 60, "after the end of the file, its last page is empty")
{
  int fd = open ("file", O_RDWR | O_CREAT, 0700);
  CHECK (write (fd, "hello", 5) == 5);
  char *memory = map (1, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  /* On Cygwin, only the first 4096 bytes are there. */
  for (int i = 5; i < 4096; i++)
    {
      CHECK (memory[i] == 0);
    }
  memory[4095] = 'x';
  memory[0] = 'H';
  CHECK (munmap (memory, PAGE) == 0);
  char data[10] = "";
  CHECK (pread (fd, data, sizeof data, 0) == 5 && strcmp (data, "Hello") == 0);
}

TEST (parts, 60, "parts of mappings can be unmapped and protected")
{
  int fd = open_file (4, true);
  char *mappings[] = {
    map (4, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0),
    map (4, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0) };
  for (int i = 0; i < 2; i++)
    {
      char *memory = mappings[i];
      CHECK (munmap (memory + PAGE, PAGE) == 0);
      CHECK (mprotect (memory + 2 * PAGE, PAGE, PROT_READ) == 0);
      CHECK (touch (memory, true) == 0);
      CHECK (touch (memory + PAGE, false) == SIGSEGV);
      CHECK (touch (memory + 2 * PAGE, false) == 0);
      CHECK (touch (memory + 2 * PAGE, true) == SIGSEGV);
      CHECK (touch (memory + 3 * PAGE, true) == 0);
      CHECK (mprotect (memory + 2 * PAGE, PAGE, PROT_NONE) == 0);
      CHECK (touch (memory + 2 * PAGE, false) == SIGSEGV);
      CHECK (mprotect (memory + 2 * PAGE, PAGE, PROT_READ | PROT_WRITE) == 0);
      CHECK (is_filled (memory + 2 * PAGE, i ? 0 : 'c'));
      CHECK (touch (memory + 2 * PAGE, true) == 0);
      CHECK (munmap (memory, 4 * PAGE) == 0);
      CHECK (touch (memory + 3 * PAGE, false) == SIGSEGV);
    }
}

/* Map anonymous memory. */
static char *
map_memory (int pages, int flags)
{
  return map (pages, PROT_READ | PROT_WRITE, flags | MAP_ANONYMOUS, -1, 0);
}

/* Cygwin's mmap() reuses the unmapped part, and its malloc() calls mmap(). */
FIX (empty_memory, 60, "new memory is empty after munmap() of a part")
{
  char *memory = map_memory (32, MAP_PRIVATE);
  memset (memory, 'x', 32 * PAGE);
  CHECK (munmap (memory + 16 * PAGE, 16 * PAGE) == 0);
  CHECK (is_filled (map_memory (1, MAP_PRIVATE), 0));
  char *allocated = calloc (8, PAGE);
  for (int i = 0; i < 7; i++)
    {
      CHECK (is_filled (allocated + i * PAGE, 0));
    }
  CHECK (is_filled (memory, 'x') && is_filled (memory + 15 * PAGE, 'x'));
}

/* Cygwin has a list of the mappings of each file, and one of the anonymous
   ones, which here gets the memory of the former list of the file. */
FIX (file_and_memory, 60, "new memory isn't a part of a file")
{
  int fd = open_file (4, false);
  CHECK (munmap (map (4, PROT_READ, MAP_PRIVATE, fd, 0), 4 * PAGE) == 0);
  map_memory (1, MAP_PRIVATE);
  char *file = map (4, PROT_READ, MAP_PRIVATE, fd, 0);
  CHECK (munmap (file + 2 * PAGE, 2 * PAGE) == 0);
  char *memory = map_memory (2, MAP_PRIVATE);
  CHECK (is_filled (memory, 0) && is_filled (memory + PAGE, 0));
}

FIX (replaced_memory, 60, "MAP_FIXED replaces memory with empty memory")
{
  static const int types[] = { MAP_PRIVATE, MAP_SHARED };
  for (int i = 0; i < 2; i++)
    {
      int flags = types[i] | MAP_ANONYMOUS | MAP_FIXED;
      char *memory = map_memory (4, types[i]);
      memset (memory, 'x', 4 * PAGE);
      CHECK (mprotect (memory + PAGE, PAGE, PROT_READ) == 0);
      CHECK (munmap (memory + 2 * PAGE, PAGE) == 0);
      CHECK (mmap (memory + PAGE, 2 * PAGE, PROT_READ | PROT_WRITE, flags, -1,
		   0) == memory + PAGE);
      CHECK (is_filled (memory, 'x') && is_filled (memory + PAGE, 0));
      CHECK (is_filled (memory + 2 * PAGE, 0));
      CHECK (is_filled (memory + 3 * PAGE, 'x'));
      CHECK (touch (memory + PAGE, true) == 0);
      CHECK (touch (memory + 2 * PAGE, true) == 0);
      CHECK (mmap (memory, PAGE, PROT_NONE, flags, -1, 0) == memory);
      CHECK (touch (memory, false) == SIGSEGV);
      CHECK (mprotect (memory, PAGE, PROT_READ) == 0);
      CHECK (is_filled (memory, 0));
    }
}

FIX (replaced_by_parent, 60, "MAP_FIXED doesn't change the memory of a child")
{
  int fds[2];
  char *shared = map_memory (2, MAP_SHARED), c;
  memset (shared, 'x', 2 * PAGE);
  CHECK (pipe (fds) == 0);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      CHECK (close (fds[1]) == 0 && read (fds[0], &c, 1) == 0);
      CHECK (is_filled (shared, 'x') && is_filled (shared + PAGE, 'x'));
      _exit (0);
    }
  /* Cygwin can't do it while the child has the memory, too. */
  void *new = mmap (shared, PAGE, PROT_READ | PROT_WRITE,
		    MAP_SHARED | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
  CHECK (new == shared || errno == ENOMEM);
  CHECK (is_filled (shared, new == shared ? 0 : 'x'));
  CHECK (close (fds[1]) == 0);
  CHECK (succeeds (pid));
  CHECK (mmap (shared, PAGE, PROT_READ | PROT_WRITE,
	       MAP_SHARED | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == shared);
  CHECK (is_filled (shared, 0) && is_filled (shared + PAGE, 'x'));
}

FIX (shared_by_others, 60, "new shared memory isn't that of a child")
{
  int fds[2];
  char *shared = map_memory (2, MAP_SHARED), c;
  CHECK (pipe (fds) == 0);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      CHECK (close (fds[1]) == 0 && read (fds[0], &c, 1) == 0);
      memset (shared + PAGE, 'x', PAGE);
      _exit (0);
    }
  CHECK (munmap (shared + PAGE, PAGE) == 0);
  char *new = map_memory (1, MAP_SHARED);
  CHECK (close (fds[0]) == 0 && close (fds[1]) == 0);
  CHECK (succeeds (pid));
  CHECK (is_filled (new, 0));
}

static void
check_hole (void *memory)
{
  char *pages = memory;
  CHECK (is_filled (pages, 'x') && is_filled (pages + 3 * PAGE, 'x'));
  CHECK (touch (pages + PAGE, false) == SIGSEGV);
  CHECK (touch (pages + 2 * PAGE, true) == SIGSEGV);
  CHECK (touch (pages + 3 * PAGE, true) == 0);
}

TEST (hole_after_fork, 60, "a child doesn't get memory that isn't mapped")
{
  static const int types[] = { MAP_PRIVATE, MAP_SHARED };
  for (int i = 0; i < 2; i++)
    {
      char *memory = map_memory (4, types[i]);
      memset (memory, 'x', 4 * PAGE);
      CHECK (munmap (memory + PAGE, 2 * PAGE) == 0);
      CHECK (succeeds (start_child (check_hole, memory)));
      check_hole (memory);
    }
}

FIX (protect_hole, 60, "mprotect() fails for memory that isn't mapped")
{
  char *memory = map_memory (3, MAP_PRIVATE);
  CHECK (munmap (memory + PAGE, PAGE) == 0);
  CHECK (mprotect (memory, 3 * PAGE, PROT_READ) == -1 && errno == ENOMEM);
  CHECK (touch (memory + PAGE, false) == SIGSEGV);
}

TEST (execute, 60, "code in a mapped file can run if the file is executable")
{
  static const unsigned char code[] = {
    0xb8, 42, 0, 0, 0,		/* mov $42, %eax */
    0xc3 };			/* ret */
  int fd = open ("code", O_RDWR | O_CREAT, 0700);
  CHECK (write (fd, code, sizeof code) == sizeof code);
  int (*function) (void)
    = (int (*) (void)) map (1, PROT_READ | PROT_EXEC, MAP_PRIVATE, fd, 0);
  CHECK (function () == 42);
#ifdef __CYGWIN__
  /* Windows doesn't allow it otherwise. */
  fd = open_file (1, false);
  CHECK (mmap (NULL, PAGE, PROT_READ | PROT_EXEC, MAP_PRIVATE, fd, 0)
	 == MAP_FAILED && errno == EACCES);
#endif
}

/* Return whether mmap() fails with that error, for one page. */
static bool
map_fails (int protection, int flags, int fd, off_t offset, int error)
{
  return mmap (NULL, PAGE, protection, flags, fd, offset) == MAP_FAILED
	 && errno == error;
}

TEST (errors, 60, "mmap() fails for good reasons, and unlocks everything")
{
  CHECK (close (open_file (1, true)) == 0);
  int fd = open ("program", O_RDONLY), writer = open ("program", O_WRONLY);
  int closed = dup (fd), path = open ("program", O_PATH);

  CHECK (close (closed) == 0);
  CHECK (map_fails (PROT_READ, MAP_PRIVATE, closed, 0, EBADF));
  check_unlocked ();
  CHECK (map_fails (PROT_READ, MAP_PRIVATE, path, 0, EBADF));
  check_unlocked ();
  CHECK (map_fails (PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0, EACCES));
  check_unlocked ();
  CHECK (map_fails (PROT_READ, MAP_SHARED, writer, 0, EACCES));
  check_unlocked ();
  CHECK (map_fails (PROT_READ, MAP_PRIVATE, fd, 1, EINVAL));
  CHECK (map_fails (PROT_READ, 0, fd, 0, EINVAL));
  CHECK (mmap (NULL, 0, PROT_READ, MAP_PRIVATE, fd, 0) == MAP_FAILED
	 && errno == EINVAL);
  check_unlocked ();
  map (1, PROT_READ, MAP_PRIVATE, fd, 0);
  check_unlocked ();
  /* An anonymous mapping ignores the descriptor. */
  map (1, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, closed, 0);
  check_unlocked ();
}

TEST (dev_zero, 60, "a mapping of /dev/zero is empty memory")
{
  int fd = open ("/dev/zero", O_RDWR);
  char *memory = map (2, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd, 0);
  CHECK (close (fd) == 0);
  CHECK (is_filled (memory, 0) && is_filled (memory + PAGE, 0));
  memset (memory, 'x', 2 * PAGE);
  CHECK (munmap (memory, 2 * PAGE) == 0);
  check_unlocked ();
}

/*** Several threads ***/

static int target;
static volatile bool stop;

/* Keep replacing the target, or closing and reopening it. */
static void *
keep_changing (void *closing)
{
  while (!stop)
    {
      int fd = open (names[rand () / 16 % 2], O_RDWR);
      CHECK (fd >= 0);
      if (fd != target)
	{
	  CHECK (dup2 (fd, target) == target);
	  CHECK (close (fd) == 0);
	}
      if (closing)
	{
	  close (target);
	}
    }
  return NULL;
}

/* Map the target while another thread keeps changing it. */
static void
map_while_changing (bool closing)
{
  int mapped = 0, failed = 0;
  CHECK (close (open_file (2, true)) == 0);
  target = 100;
  CHECK (dup2 (open_file (2, false), target) == target);
  pthread_t thread = start_thread (keep_changing, closing ? &target : NULL);
  for (double end = now () + 2500; now () < end; )
    {
      char *memory = mmap (NULL, 2 * PAGE, PROT_READ | PROT_WRITE, MAP_SHARED,
			   target, 0);
      if (memory == MAP_FAILED)
	{
	  CHECK (closing && errno == EBADF);
	  failed++;
	}
      else
	{
	  CHECK (is_filled (memory, 'a') && is_filled (memory + PAGE, 'b'));
	  CHECK (munmap (memory, 2 * PAGE) == 0);
	  mapped++;
	}
    }
  stop = true;
  CHECK (ends (thread, 10000));
  CHECK (mapped > 0 && (failed > 0) == closing);
}

FIX (replaced_meanwhile, 60, "mmap() works while dup2() replaces the file")
{
  map_while_changing (false);
}

FIX (closed_meanwhile, 60, "mmap() works or fails while others close the file")
{
  map_while_changing (true);
}
