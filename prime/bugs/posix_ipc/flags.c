/* shm_open () with O_CLOEXEC etc. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

int
main (void)
{
  static const struct { int flag; const char *name; } t[] = {
    { O_CLOEXEC, "O_CLOEXEC" }, { O_NOFOLLOW, "O_NOFOLLOW" }, { O_NONBLOCK, "O_NONBLOCK" } };
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 3; i++)
    {
      shm_unlink ("/wb-flags");
      errno = 0;
      int fd = shm_open ("/wb-flags", O_RDWR | O_CREAT | O_EXCL | t[i].flag, 0600);
      printf ("%s: shm_open() with %s returned %d (%s), expected a descriptor\n",
	      fd < 0 ? "BUG" : "ok", t[i].name, fd, strerror (errno));
    }
  shm_unlink ("/wb-flags");
  return 0;
}
