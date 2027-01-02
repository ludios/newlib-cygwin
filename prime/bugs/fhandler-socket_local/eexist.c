/* If two sockets are bound to one name at the same time, bind() fails with EEXIST. */
#include "u.h"
static pthread_barrier_t b; static int res[2], er[2]; enum { N = 100 };
static void *go (void *a) { int i = (long) a; for (int j = 0; j < N; j++) { int fd = socket (AF_UNIX, SOCK_DGRAM, 0); pthread_barrier_wait (&b); res[i] = bind_to (fd, "race"); er[i] = errno; pthread_barrier_wait (&b); pthread_barrier_wait (&b); close (fd); } return 0; }
int main (void)
{
  START (); unlink ("race"); pthread_barrier_init (&b, 0, 3); pthread_t t; int exist = 0, inuse = 0;
  for (long i = 0; i < 2; i++) pthread_create (&t, 0, go, (void *) i);
  for (int j = 0; j < N; j++) { pthread_barrier_wait (&b); pthread_barrier_wait (&b); for (int i = 0; i < 2; i++) if (res[i]) { exist += er[i] == EEXIST; inuse += er[i] == EADDRINUSE; } unlink ("race"); pthread_barrier_wait (&b); }
  printf ("%s: bind() has failed %d times with EEXIST, %d times with EADDRINUSE, expected only EADDRINUSE\n", exist ? "BUG" : "ok", exist, inuse);
}
