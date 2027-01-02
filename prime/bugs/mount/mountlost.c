/* Two processes that mount something at the same time lose a mount. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <mntent.h>
#include <sys/mount.h>
#include <sys/wait.h>
#include <sys/mman.h>
static int mounted (const char *name)
{
  struct mntent *m;
  int n = 0;
  FILE *f = setmntent (MOUNTED, "r");
  while ((m = getmntent (f)) && strncmp (m->mnt_dir, "/cygdrive", 9))
    n += !strcmp (m->mnt_dir, name);
  endmntent (f);
  return n;
}
int main (void)
{
  volatile int *c = mmap (0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  int lost = 0, twice = 0, n;
  setvbuf (stdout, NULL, _IONBF, 0);
  for (n = 0; n < 300; n++)
    {
      c[0] = c[1] = c[2] = 0;
      for (int i = 0; i < 2; i++)
        if (!fork ())
          {
            __sync_add_and_fetch (&c[0], 1);
            while (c[0] < 2) ;
            if (mount ("C:/b", i ? "/b1" : "/b0", 0))
              c[1 + i] = 1;
            _exit (0);
          }
      wait (0); wait (0);
      int a = mounted ("/b0"), b = mounted ("/b1");
      if (!c[1] && !c[2] && (!a || !b)) lost++;
      if (a > 1 || b > 1) twice++;
      while (!umount ("/b0")) ;
      while (!umount ("/b1")) ;
    }
  printf ("%s %d of %d times, one of two mounts at the same time is missing, although both mount() succeeded; %d times, one is there twice; expected 0\n",
          lost ? "BUG" : "ok", lost, n, twice);
  return 0;
}
