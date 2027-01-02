/* TIOCGWINSZ in a background process, with TOSTOP (stty tostop) */
#include "pt.h"
int main (void)
{
  int p[2], st;
  setvbuf (stdout, NULL, _IONBF, 0);
  pipe (p);
  if (forkpty (&m, NULL, NULL, NULL) == 0)
    {
      struct termios t;
      struct winsize w;
      tcgetattr (0, &t); t.c_lflag |= TOSTOP; tcsetattr (0, TCSANOW, &t);
      pid_t c = fork ();
      if (c == 0) { setpgid (0, 0); usleep (200000); _exit (ioctl (0, TIOCGWINSZ, &w)); }
      waitpid (c, &st, WUNTRACED);
      write (p[1], &st, sizeof st);
      kill (c, SIGKILL);
      _exit (0);
    }
  read (p[0], &st, sizeof st);
  result (WIFSTOPPED (st), "TIOCGWINSZ in the background %s (expected: returns 0)", WIFSTOPPED (st) ? "stops the process" : "returns 0");
}
