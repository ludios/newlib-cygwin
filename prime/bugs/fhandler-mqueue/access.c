/* mq_send() works with O_RDONLY, mq_receive() with O_WRONLY. */
#include "common.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char b[64];
  make ("/access", 4, 64, 0);
  mqd_t r = mq_open ("/access", O_RDONLY | O_NONBLOCK);
  mqd_t w = mq_open ("/access", O_WRONLY | O_NONBLOCK);
  errno = 0;
  int n = mq_send (r, "x", 1, 0);
  printf ("%s: mq_send() with O_RDONLY: %d, %s, expected -1, EBADF\n",
	  n == -1 && errno == EBADF ? "ok" : "BUG", n, strerror (errno));
  mq_send (w, "x", 1, 0);
  errno = 0;
  n = mq_receive (w, b, sizeof b, NULL);
  printf ("%s: mq_receive() with O_WRONLY: %d, %s, expected -1, EBADF\n",
	  n == -1 && errno == EBADF ? "ok" : "BUG", n, strerror (errno));
  mq_unlink ("/access");
}
