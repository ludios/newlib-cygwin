/* con.h: run test () in a new, hidden console, and print what it reports */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/cygwin.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <asm/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#include <windows.h>

static int report_fd = 1;
static int main_argc;
static char **main_argv;

/* Like printf(), but to the standard output of the first process, which isn't
   the console */
static void
report (const char *format, ...)
{
  char text[4000];
  va_list args;
  va_start (args, format);
  int n = vsnprintf (text, sizeof text, format, args);
  va_end (args);
  (void) !write (report_fd, text, n);
}

static double
now (void)
{
  struct timespec t;
  clock_gettime (CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

/* Press and release a key: a UTF-16 unit and/or a virtual key */
static void
press (WCHAR c, WORD key, DWORD state)
{
  DWORD n;
  HANDLE h = CreateFileA ("CONIN$", GENERIC_READ | GENERIC_WRITE,
			  FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
			  OPEN_EXISTING, 0, NULL);
  INPUT_RECORD r[2] = {};
  for (int i = 0; i < 2; i++)
    {
      r[i].EventType = KEY_EVENT;
      r[i].Event.KeyEvent.bKeyDown = !i;
      r[i].Event.KeyEvent.wRepeatCount = 1;
      r[i].Event.KeyEvent.wVirtualKeyCode = key;
      r[i].Event.KeyEvent.uChar.UnicodeChar = c;
      r[i].Event.KeyEvent.dwControlKeyState = state;
    }
  if (!WriteConsoleInputW (h, r, 2, &n))
    report ("WriteConsoleInput: %u\n", (unsigned) GetLastError ());
  CloseHandle (h);
}

static void
type (const char *s)
{
  while (*s)
    press ((unsigned char) *s++, 0, 0);
}

static void
set_raw (int vmin, int vtime)
{
  struct termios t;
  tcgetattr (0, &t);
  cfmakeraw (&t);
  t.c_cc[VMIN] = vmin;
  t.c_cc[VTIME] = vtime;
  tcsetattr (0, TCSANOW, &t);
}

static HANDLE
screen (void)
{
  return CreateFileA ("CONOUT$", GENERIC_READ | GENERIC_WRITE,
		      FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
		      0, NULL);
}

/* The text in a line of the screen buffer, without spaces at the end, as
   UTF-8 */
static char *
line (int y)
{
  static char out[8][1000];
  static int next;
  char *s = out[next++ % 8];
  WCHAR w[250];
  DWORD n = 0;
  HANDLE h = screen ();
  ReadConsoleOutputCharacterW (h, w, 80, (COORD) { 0, y }, &n);
  CloseHandle (h);
  while (n && (w[n - 1] == ' ' || !w[n - 1]))
    n--;
  s[WideCharToMultiByte (CP_UTF8, 0, w, n, s, 999, NULL, NULL)] = 0;
  return s;
}

static COORD
cursor (void)
{
  CONSOLE_SCREEN_BUFFER_INFO b = {};
  HANDLE h = screen ();
  GetConsoleScreenBufferInfo (h, &b);
  CloseHandle (h);
  return b.dwCursorPosition;
}

static void
out (const char *s)
{
  (void) !write (1, s, strlen (s));
}

static void test (void);

/* Start this program again in a new console. Return its exit status. */
static DWORD
start_in_console (const char *args, int seconds)
{
  char program[MAX_PATH], directory[MAX_PATH], command[MAX_PATH + 1000];
  STARTUPINFOA si = { .cb = sizeof si, .dwFlags = STARTF_USESHOWWINDOW,
		      .wShowWindow = SW_HIDE };
  PROCESS_INFORMATION pi;
  DWORD status;
  GetModuleFileNameA (NULL, program, sizeof program);
  snprintf (command, sizeof command, "\"%s\" %s", program, args);
  cygwin_conv_path (CCP_POSIX_TO_WIN_A, ".", directory, sizeof directory);
  if (!CreateProcessA (program, command, NULL, NULL, FALSE, CREATE_NEW_CONSOLE,
		       NULL, directory, &si, &pi))
    printf ("CreateProcess: %u\n", (unsigned) GetLastError ());
  if (WaitForSingleObject (pi.hProcess, seconds * 1000) != WAIT_OBJECT_0)
    {
      TerminateProcess (pi.hProcess, 99);
      WaitForSingleObject (pi.hProcess, 5000);
      status = 99;
    }
  else
    GetExitCodeProcess (pi.hProcess, &status);
  return status;
}

#ifndef SECONDS
#define SECONDS 15
#endif

int
main (int argc, char **argv)
{
  char name[60], text[4000], args[1000] = "";
  ssize_t n;
  main_argc = argc;
  main_argv = argv;
  setvbuf (stdout, NULL, _IONBF, 0);
  if (getenv ("IN_CONSOLE"))
    {
      report_fd = open (getenv ("IN_CONSOLE"), O_WRONLY | O_APPEND | O_CLOEXEC);
      test ();
      _exit (0);
    }
  sprintf (name, "report-%d", getpid ());
  close (open (name, O_CREAT | O_TRUNC | O_WRONLY, 0666));
  SetEnvironmentVariableA ("IN_CONSOLE", name);
  for (int i = 1; i < argc; i++)
    strcat (strcat (args, " "), argv[i]);
  DWORD status = start_in_console (args, SECONDS);
  int fd = open (name, O_RDONLY);
  while ((n = read (fd, text, sizeof text)) > 0)
    (void) !write (1, text, n);
  unlink (name);
#ifdef ENDED
  ENDED (status);
#else
  if (status)
    printf ("the process in the console ended with status %#x\n",
	    (unsigned) status);
#endif
  return 0;
}
