/* writev() of 2 GB.  To need only 16 MB of memory, the source, and what
   malloc() returns to writev(), are the same file, mapped many times.  For
   that, the program has its own malloc(), which also puts a page behind the
   buffer, to see whether writev() writes there. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/mman.h>
#include <sys/uio.h>

#define GB (1UL << 30)
#define PIECE (16UL << 20)
static _Alignas (16) char pool[32 << 20];
static size_t used;
static char *behind;

static char *
repeat (size_t size, size_t extra)
{
  int fd = open ("writev_2g.tmp", O_RDWR | O_CREAT, 0600);
  ftruncate (fd, PIECE);
  char *m = mmap (NULL, size + extra, PROT_NONE,
		  MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
  munmap (m, size + extra);
  for (size_t i = 0; i < size; i += PIECE)
    if (mmap (m + i, PIECE, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, fd, 0)
	== MAP_FAILED)
      {
	perror ("mmap");
	_exit (1);
      }
  if (extra
      && mmap (m + size, extra, PROT_READ | PROT_WRITE,
	       MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == MAP_FAILED)
    perror ("mmap");
  close (fd);
  return m;
}

void *
malloc (size_t n)
{
  if (n == 2 * GB)
    {
      char *m = repeat (n, 65536);
      behind = m + n;
      return m;
    }
  n = (n + 31) & ~15UL;
  size_t at = __sync_fetch_and_add (&used, n);
  if (at + n > sizeof pool)
    return NULL;
  *(size_t *) (pool + at) = n - 16;
  return pool + at + 16;
}
void free (void *p) {}
void *calloc (size_t a, size_t b) { void *p = malloc (a * b); if (p) memset (p, 0, a * b); return p; }
void *realloc (void *p, size_t n)
{
  void *q = malloc (n);
  if (q && p)
    { size_t o = ((size_t *) p)[-2]; memcpy (q, p, o < n ? o : n); }
  return q;
}

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  /* An array of 2 GB + 16 MB, of which 2 GB are to be written */
  char *m = repeat (2 * GB + PIECE, 0);
  memset (m, 'x', PIECE);
  struct iovec iov[2] = { { m, GB }, { m + GB, GB } };
  int fd = open ("/dev/null", O_WRONLY);
  errno = 0;
  long n = writev (fd, iov, 2);
  printf ("%s writev () of 1 GB + 1 GB to /dev/null: %ld, %s; "
	  "expected %lu (Linux: 2147479552)\n",
	  n > 0 ? "ok" : "BUG", n, strerror (errno), 2 * GB);
  if (behind)
    printf ("%s the byte behind the internal buffer is %d; expected 0\n",
	    *behind ? "BUG" : "ok", *behind);
  unlink ("writev_2g.tmp");
  return 0;
}
