/* More lines than fit into the pipe (128 KB) are written to the master before a program reads them, e.g. a large paste in canonical mode */
#include "pt.h"
int main (void)
{
  struct termios t;
  start ();
  tcgetattr (s, &t); t.c_lflag &= ~ECHO; tcsetattr (s, TCSANOW, &t);
  enum { SIZE = 135000 };
  char *text = malloc (SIZE + 300), *all = calloc (1, 2 * SIZE);
  int size = 0, done = 0, got = 0, n;
  for (int i = 0; size < SIZE; i++)
    size += sprintf (text + size, "%06d %0*d\n", i, 1 + i * 37 % 150, 0);
  fcntl (m, F_SETFL, O_RDWR | O_NONBLOCK);
  fcntl (s, F_SETFL, O_RDWR | O_NONBLOCK);
  while (done < size && (n = write (m, text + done, size - done)) > 0) done += n;
  for (int idle = 0; idle < 50; usleep (10000))
    {
      if (done < size && (n = write (m, text + done, size - done)) > 0) done += n;
      if ((n = read (s, all + got, 4096)) > 0) { got += n; idle = 0; } else idle++;
    }
  n = 0; while (n < got && all[n] == text[n]) n++;
  result (done != size || n != size, "write() took %d of %d bytes, read() returned %d, which are right up to byte %d", done, size, got, n);
}
