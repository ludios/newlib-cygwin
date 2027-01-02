/* tcgetattr() fails if a Windows program has set an unusual speed. */
#include "ser.h"
#include <windows.h>
int main ()
{
  struct termios t;
  DCB dcb = { .DCBlength = sizeof dcb };
  start ();
  close (tty);
  HANDLE h = CreateFileA ("\\\\.\\COM2", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
  BOOL a = GetCommState (h, &dcb);
  DWORD old = dcb.BaudRate;
  dcb.BaudRate = 14400;
  BOOL b = SetCommState (h, &dcb);
  CloseHandle (h);
  tty = port ("/dev/ttyS1", O_RDWR);
  errno = 0;
  int n = tcgetattr (tty, &t), e = errno;
  printf ("%s: (GetCommState %d SetCommState %d) speed 14400: tcgetattr() = %s (expected: 0)\n", n ? "BUG" : "ok", a, b, result (n, e));
  close (tty);
  h = CreateFileA ("\\\\.\\COM2", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
  GetCommState (h, &dcb);
  dcb.BaudRate = old;
  SetCommState (h, &dcb);
  CloseHandle (h);
  return 0;
}
