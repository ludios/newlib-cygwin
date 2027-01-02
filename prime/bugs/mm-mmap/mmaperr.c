/* mmap() doesn't fail, or fails with the wrong errno. */
#include "common.h"

static void
check (const char *what, size_t len, int prot, int flags, int fd, int expected)
{
  errno = 0;
  void *p = mmap (NULL, len, prot, flags, fd, 0);
  int err = p == MAP_FAILED ? errno : 0;
  printf ("%s: mmap() of %s: %s, expected %s\n", err == expected ? "ok" : "BUG",
	  what, err ? strerror (err) : "success", strerror (expected));
}

int
main ()
{
  setup ();
  check ("64 TB", 1UL << 46, RW, ANON, -1, ENOMEM);
  check ("2^62 bytes", 1UL << 62, RW, ANON, -1, ENOMEM);
  check ("a directory", page, PROT_READ, MAP_PRIVATE, open (".", O_RDONLY),
	 ENODEV);
  check ("descriptor -1 without MAP_ANONYMOUS", page, PROT_READ, MAP_PRIVATE,
	 -1, EBADF);
}
