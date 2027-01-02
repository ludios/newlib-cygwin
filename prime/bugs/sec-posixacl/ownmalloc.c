/* In a program with its own malloc(), acl_free() doesn't free the entries of an ACL.  */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <stddef.h>
#include <sys/acl.h>
#include <acl/libacl.h>

static _Alignas (16) char pool[32 << 20];
static size_t used;
static long blocks;

void *malloc (size_t n)
{
  n = (n + 31) & ~(size_t) 15;
  size_t at = __atomic_fetch_add (&used, n, __ATOMIC_SEQ_CST);
  if (at + n > sizeof pool) { errno = ENOMEM; return NULL; }
  __atomic_fetch_add (&blocks, 1, __ATOMIC_SEQ_CST);
  *(size_t *) (pool + at) = n - 16;
  return pool + at + 16;
}
void free (void *p) { if (p) __atomic_fetch_sub (&blocks, 1, __ATOMIC_SEQ_CST); }
void *calloc (size_t a, size_t b) { void *p = malloc (a * b); if (p) memset (p, 0, a * b); return p; }
void *realloc (void *p, size_t n)
{
  void *q = malloc (n);
  if (q && p) { size_t o = ((size_t *) p)[-2]; memcpy (q, p, o < n ? o : n); free (p); }
  return q;
}
void *memalign (size_t a, size_t n) { return NULL; }
int posix_memalign (void **p, size_t a, size_t n) { return ENOMEM; }

int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  acl_free (acl_from_mode (0755));
  long before = blocks;
  for (int i = 0; i < 100; ++i)
    {
      errno = 0;
      if (acl_free (acl_from_mode (0755)))
	perror ("acl_free");
    }
  printf ("%s: 100 times acl_from_mode() and acl_free() leave %ld blocks, expected 0\n", blocks - before > 0 ? "BUG" : "ok", blocks - before);
  return 0;
}
