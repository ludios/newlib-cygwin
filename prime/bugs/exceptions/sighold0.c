/* Signal 0 is invalid: sighold() etc. must fail with EINVAL. */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
static void h (int s) {}
#define CHECK(call, error) do { errno = 0; long r = (long) call; int e = errno; printf ("%s: " #call " = %ld, errno %d; expected: -1, EINVAL (%d)\n", r == error && e == EINVAL ? "ok" : "BUG", r, e, EINVAL); } while (0)
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  CHECK (sighold (0), -1);
  CHECK (sigrelse (0), -1);
  CHECK (sigignore (0), -1);
  CHECK (sigset (0, h), (long) SIG_ERR);
  return 0;
}
