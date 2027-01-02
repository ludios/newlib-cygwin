/* listxattr() leaves out attributes if another process changes one, or if
   another thread calls flistxattr() with the same descriptor. */
#include "xa.h"
static int fd;
static int full (const char *b, long n)
{
  int seen = 0;
  for (const char *p = b; p < b + n; p += strlen (p) + 1)
    seen |= !strcmp (p, "user.one") | !strcmp (p, "user.two") << 1 | !strcmp (p, "user.three") << 2;
  return n < 0 || seen == 7;
}
static void *lister (void *a)
{
  char b[500]; long bad = 0;
  for (int i = 0; i < 2000; i++) bad += !full (b, flistxattr (fd, b, sizeof b));
  return (void *) bad;
}
int main (void)
{
  start ();
  setxattr ("f", "user.one", "1", 1, 0); setxattr ("f", "user.two", "1", 1, 0); setxattr ("f", "user.three", "1", 1, 0);
  fd = open ("f", O_RDWR);
  pthread_t t[2]; void *bad[2]; int inc = 0; char b[500];
  for (int i = 0; i < 2; i++) pthread_create (t + i, NULL, lister, NULL);
  for (int i = 0; i < 2; i++) pthread_join (t[i], bad + i);
  pid_t pid = fork ();
  if (!pid) for (;;) { setxattr ("f", "user.tmp", "1", 1, 0); removexattr ("f", "user.tmp"); }
  usleep (100000);
  for (int i = 0; i < 2000; i++) inc += !full (b, listxattr ("f", b, sizeof b));
  kill (pid, SIGKILL); wait (NULL);
  long b2 = (long) bad[0] + (long) bad[1];
  printf ("%s: incomplete lists without an error: %ld of 4000 from flistxattr() in 2 threads, %d of 2000 from listxattr() while a process sets and removes another attribute, expected 0\n", b2 || inc ? "BUG" : "ok", b2, inc);
}
