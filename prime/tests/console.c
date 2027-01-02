/* console.c: test programs in Windows consoles, /dev/cons* and /dev/tty

   Each test runs in a new console, which nobody sees. */

#include "test.h"

#ifdef __CYGWIN__
#include <sys/ioctl.h>
#include <termios.h>

/* A new console */
struct console
{
  HANDLE owner;		/* The first process in it */
  char name[40];	/* A symbolic link to e.g. /dev/cons1 */
};

/* Start a new process in a new console, which has no visible window, and let it
   call run(). */
static struct console
start_console (void (*run) (void))
{
  char program[MAX_PATH], directory[MAX_PATH], offset[20], tty[20];
  STARTUPINFOA start = { .cb = sizeof start, .dwFlags = STARTF_USESHOWWINDOW,
			 .wShowWindow = SW_HIDE };
  PROCESS_INFORMATION process;
  struct console new;

  /* It runs this program, too, maybe at another address. */
  snprintf (offset, sizeof offset, "%td", (char *) run - (char *) main);
  CHECK (SetEnvironmentVariableA ("RUN_IN_CONSOLE", offset));
  CHECK (GetModuleFileNameA (NULL, program, sizeof program));
  CHECK (cygwin_conv_path (CCP_POSIX_TO_WIN_A, ".", directory,
			   sizeof directory) == 0);
  CHECK (CreateProcessA (program, NULL, NULL, NULL, FALSE, CREATE_NEW_CONSOLE,
			 NULL, directory, &start, &process));
  CloseHandle (process.hThread);
  new.owner = process.hProcess;
  snprintf (new.name, sizeof new.name, "console-%u",
	    (unsigned) process.dwProcessId);
  while (readlink (new.name, tty, sizeof tty) < 0)
    {
      CHECK (WaitForSingleObject (new.owner, 2) == WAIT_TIMEOUT);
    }
  return new;
}

/* If start_console() has started this process, do what it wants, and don't call
   main(). */
static void __attribute__ ((constructor))
run_in_console (void)
{
  const char *offset = getenv ("RUN_IN_CONSOLE");
  char name[40];
  if (offset)
    {
      void (*run) (void) = (void (*) (void)) ((char *) main + atoi (offset));
      unsetenv ("RUN_IN_CONSOLE");
      /* Nobody would see what CHECK prints to the console. */
      CHECK (freopen ("errors", "a", stderr));
      setvbuf (stderr, NULL, _IONBF, 0);
      snprintf (name, sizeof name, "console-%u",
		(unsigned) GetCurrentProcessId ());
      CHECK (symlink (ttyname (0), name) == 0);
      run ();
      _exit (0);
    }
}

/* Call run() in a new console, and return the exit status. */
static int
test_in_console (void (*run) (void))
{
  struct console console = start_console (run);
  DWORD status;
  char text[4096];
  ssize_t size;
  WaitForSingleObject (console.owner, INFINITE);
  CHECK (GetExitCodeProcess (console.owner, &status));
  int errors = open ("errors", O_RDONLY);
  while ((size = read (errors, text, sizeof text)) > 0)
    {
      CHECK (write (STDERR_FILENO, text, size) == size);
    }
  if (status > 255)
    {
      fprintf (stderr, "        the console ended with status %#x\n",
	       (unsigned) status);
      return FAILED;	/* A signal has ended it. */
    }
  return status;
}

/* Run a test as a child of the first process in a console, which stays there,
   as a shell does, also after Ctrl+C.  Otherwise, Windows would close the
   console as soon as the test leaves it, e.g. to look at another one. */
static void
shell (void (*test) (void))
{
  int status;
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      test ();
      _exit (0);
    }
  CHECK (signal (SIGINT, SIG_IGN) != SIG_ERR);
  CHECK (waitpid (pid, &status, 0) == pid);
  if (WIFSIGNALED (status))
    {
      fprintf (stderr, "        ended by signal %d\n", WTERMSIG (status));
    }
  _exit (WIFEXITED (status) ? WEXITSTATUS (status) : FAILED);
}

/* CONSOLE (kind, ...) {...}: like kind (...) {...}, but the test runs in a new
   console, which is its standard input and output. */
#define CONSOLE(kind, name, seconds, what) \
  static void console_##name (void); \
  static void shell_##name (void) { shell (console_##name); } \
  kind (name, seconds, what) { _exit (test_in_console (shell_##name)); } \
  static void console_##name (void)

/* The first process in a console that others use: just keep it open. */
static void
stay (void)
{
  pause ();
}

static HANDLE
open_keyboard (void)
{
  return CreateFileA ("CONIN$", GENERIC_READ | GENERIC_WRITE,
		      FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
		      0, NULL);
}

/* Press and release a key in our console: a character or, if that is 0, a
   virtual key like VK_UP. */
static void
press (char character, WORD key)
{
  DWORD count;
  HANDLE keyboard = open_keyboard ();
  for (int down = 1; down >= 0; down--)
    {
      INPUT_RECORD record = { .EventType = KEY_EVENT };
      record.Event.KeyEvent.bKeyDown = down;
      record.Event.KeyEvent.wRepeatCount = 1;
      record.Event.KeyEvent.wVirtualKeyCode = key;
      record.Event.KeyEvent.uChar.UnicodeChar = character;
      CHECK (WriteConsoleInputW (keyboard, &record, 1, &count));
    }
  CloseHandle (keyboard);
}

static void
type (const char *text)
{
  for (; *text; text++)
    {
      press (*text, 0);
    }
}

/* Change the size of the window of our console. */
static void
resize (int columns)
{
  SMALL_RECT window = { .Right = columns - 1, .Bottom = 24 };
  HANDLE screen = CreateFileA ("CONOUT$", GENERIC_READ | GENERIC_WRITE,
			       FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
			       OPEN_EXISTING, 0, NULL);
  CHECK (SetConsoleWindowInfo (screen, TRUE, &window));
  CloseHandle (screen);
}

/* Turn off echo and line editing. */
static void
make_raw (void)
{
  struct termios t;
  CHECK (tcgetattr (STDIN_FILENO, &t) == 0);
  cfmakeraw (&t);
  CHECK (tcsetattr (STDIN_FILENO, TCSANOW, &t) == 0);
}

/* Check that read() returns this text, and no more. */
static void
check_read (const char *text)
{
  char buffer[100];
  ssize_t size = read (STDIN_FILENO, buffer, sizeof buffer);
  CHECK (size == (ssize_t) strlen (text));
  CHECK (memcmp (text, buffer, size) == 0);
}

/* Use all that a process needs to own for a moment when it uses a console.
   This hangs if somebody else never gave it back. */
static void
use_console (void *unused UNUSED)
{
  struct termios t;
  CHECK (tcgetattr (STDIN_FILENO, &t) == 0);
  CHECK (tcsetattr (STDIN_FILENO, TCSANOW, &t) == 0);
  CHECK (tcflush (STDIN_FILENO, TCIFLUSH) == 0);
  CHECK (write (STDOUT_FILENO, "ok\n", 3) == 3);
}

CONSOLE (TEST, read_in_parts, 30, "read() returns what the user types")
{
  char text[10];
  CHECK (!readable (0, 0));
  type ("hello\r");
  CHECK (readable (0, -1));
  CHECK (read (0, text, 2) == 2);
  CHECK (memcmp (text, "he", 2) == 0);
  CHECK (readable (0, 0));
  check_read ("llo\n");
  CHECK (!readable (0, 0));

  make_raw ();
  type ("x\r");
  CHECK (read (0, text, 1) == 1 && text[0] == 'x');
  CHECK (readable (0, 0));
  CHECK (read (0, text, 10) == 1 && text[0] == '\r');
}

CONSOLE (FIX, bad_read, 30,
	 "read() with an invalid pointer doesn't make others hang")
{
  type ("lost\r");
  CHECK (read (0, (void *) 1, 10) == -1 && errno == EFAULT);
  CHECK (succeeds (start_child (use_console, NULL)));
}

CONSOLE (FIX, bad_write, 30,
	 "write() with an invalid pointer doesn't make others hang")
{
  CHECK (write (1, (void *) 1, 10) == -1 && errno == EFAULT);
  CHECK (succeeds (start_child (use_console, NULL)));
}

/* A Windows program can turn off that Windows itself translates these keys. */
CONSOLE (FIX, keys_of_xterm, 30,
	 "Cygwin translates keys as xterm does if Windows doesn't")
{
  static const struct { WORD key; const char *text; } keys[] = {
    { VK_UP, "\033[A" }, { VK_HOME, "\033[H" }, { VK_END, "\033[F" },
    { VK_F1, "\033OP" }, { VK_F4, "\033OS" }, { VK_F5, "\033[15~" } };
  DWORD mode;
  HANDLE keyboard = open_keyboard ();
  CHECK (setenv ("TERM", "xterm", 1) == 0);
  make_raw ();
  CHECK (!readable (0, 0));	/* This sets the mode of the console. */
  CHECK (GetConsoleMode (keyboard, &mode));
  CHECK (SetConsoleMode (keyboard, mode & ~ENABLE_VIRTUAL_TERMINAL_INPUT));
  for (size_t i = 0; i < sizeof keys / sizeof *keys; i++)
    {
      press (0, keys[i].key);
      CHECK (readable (0, 5000));
      check_read (keys[i].text);
    }
}

CONSOLE (FIX, nul_in_sequence, 30,
	 "a NUL byte in an escape sequence is ignored")
{
  char title[100];
  CHECK (write (1, "\033\0", 2) == 2);
  CHECK (write (1, "]0;ti\0tle\a", 10) == 10);
  CHECK (GetConsoleTitleA (title, sizeof title));
  CHECK (strcmp (title, "title") == 0);
}

static void *
type_slowly (void *text)
{
  for (const char *c = text; *c; c++)
    {
      sleep_ms (100);
      press (*c, 0);
    }
  return NULL;
}

CONSOLE (FIX, read_goes_on, 30,
	 "only signals with a handler interrupt read()")
{
  sigset_t set;
  char c;
  handle_signal (SIGINT, SIG_IGN, 0);
  start_thread (type_slowly, "\3\3\3ok\r");
  check_read ("ok\n");

  sigemptyset (&set);
  sigaddset (&set, SIGINT);
  CHECK (sigprocmask (SIG_BLOCK, &set, NULL) == 0);
  handle_signal (SIGINT, count_signal, 0);
  start_thread (type_slowly, "\3\3\3ok\r");
  check_read ("ok\n");

  start_thread (type_slowly, "\3\3\3\3\3");
  CHECK (sigprocmask (SIG_UNBLOCK, &set, NULL) == 0);
  CHECK (read (0, &c, 1) == -1 && errno == EINTR);
  CHECK (signals > 0);
}

CONSOLE (FIX, poll_goes_on, 30,
	 "only signals with a handler interrupt poll()")
{
  sigset_t set;
  struct pollfd keyboard = { 0, POLLIN, 0 };
  handle_signal (SIGINT, SIG_IGN, 0);
  start_thread (type_slowly, "\3\3\3ok\r");
  CHECK (readable (0, 5000));
  check_read ("ok\n");

  sigemptyset (&set);
  sigaddset (&set, SIGINT);
  CHECK (sigprocmask (SIG_BLOCK, &set, NULL) == 0);
  handle_signal (SIGINT, count_signal, 0);
  start_thread (type_slowly, "\3\3\3ok\r");
  CHECK (readable (0, 5000));
  check_read ("ok\n");

  CHECK (sigprocmask (SIG_UNBLOCK, &set, NULL) == 0);
  CHECK (signals == 1);
  start_thread (type_slowly, "\3");
  CHECK (poll (&keyboard, 1, 5000) == -1 && errno == EINTR);
  CHECK (signals == 2);
}

/* Copy what the user types to a pipe. */
static void
copy_keys (void *pipe)
{
  char c;
  handle_signal (SIGWINCH, count_signal, 0);
  while (true)
    {
      if (read (0, &c, 1) == 1)
	{
	  CHECK (write (*(int *) pipe, &c, 1) == 1);
	}
    }
}

CONSOLE (RARE, key_after_resize, 30,
	 "a key isn't lost if the size of the window has just changed")
{
  int fds[2];
  char c;
  make_raw ();
  CHECK (pipe (fds) == 0);
  start_child (copy_keys, &fds[1]);
  for (int i = 0; i < 40; i++)
    {
      spin_ms (rand () % 500 / 10.0);	/* A thread looks every 40 ms or so. */
      resize (i % 2 ? 100 : 80);
      sleep_ms (30);
      press ('x', 0);
      CHECK (readable (fds[0], 2000));
      CHECK (read (fds[0], &c, 1) == 1 && c == 'x');
    }
}

CONSOLE (FIX, each_resize_signals, 30,
	 "each change of the size sends SIGWINCH to a program that calls poll()")
{
  struct pollfd keyboard = { 0, POLLIN, 0 };
  struct winsize size;
  handle_signal (SIGWINCH, count_signal, SA_RESTART);
  CHECK (ioctl (0, TIOCGWINSZ, &size) == 0);
  for (int i = 0; i < 20; i++)
    {
      int before = signals;
      double end = now () + 2000;
      resize (size.ws_col == 80 ? 100 : 80);
      while (signals == before)
	{
	  CHECK (now () < end);
	  (void) poll (&keyboard, 1, 16);
	  CHECK (ioctl (0, TIOCGWINSZ, &size) == 0);
	}
    }
}

/* Leave the console, as a daemon does, so that the next close() is the last one
   in this process.  This must be a child process. */
static void
leave_console (void)
{
  CHECK (setsid () > 0);
  CHECK (close (0) == 0);
  CHECK (close (1) == 0);
}

/* The name of the console that the functions below open */
static char tty[40];

static int
open_tty (int flags)
{
  int fd = open (tty, O_RDWR | O_NOCTTY | flags);
  CHECK (fd >= 0);
  return fd;
}

static void *
poll_until_closed (void *fd)
{
  CHECK (poll_one (*(int *) fd, POLLIN, -1) == POLLNVAL);
  return NULL;
}

static void
close_during_poll (void *unused UNUSED)
{
  leave_console ();
  int fd = open_tty (0);
  pthread_t thread = start_thread (poll_until_closed, &fd);
  CHECK (!ends (thread, 200));
  CHECK (close (fd) == 0);
  CHECK (ends (thread, 10000));
}

CONSOLE (FIX, close_during_poll, 30,
	 "poll() ends if another thread closes the console")
{
  strcpy (tty, ttyname (0));
  CHECK (succeeds (start_child (close_during_poll, NULL)));
  use_console (NULL);
}

static void *
read_closed (void *fd)
{
  char c;
  CHECK (read (*(int *) fd, &c, 1) == -1 && errno == EBADF);
  return NULL;
}

static void
close_during_read (void *unused UNUSED)
{
  leave_console ();
  int fd = open_tty (0);
  pthread_t thread = start_thread (read_closed, &fd);
  CHECK (!ends (thread, 200));
  CHECK (close (fd) == 0);
  /* As the console is still open elsewhere, this doesn't end read(), yet. */
  CHECK (kill (getppid (), SIGUSR1) == 0);
  CHECK (ends (thread, 10000));
}

CONSOLE (FIX, close_during_read, 30,
	 "read() doesn't take input after another thread closed the console")
{
  sigset_t set;
  int signal;
  strcpy (tty, ttyname (0));
  sigemptyset (&set);
  sigaddset (&set, SIGUSR1);
  CHECK (sigprocmask (SIG_BLOCK, &set, NULL) == 0);
  pid_t pid = start_child (close_during_read, NULL);
  CHECK (sigwait (&set, &signal) == 0);
  type ("hello\r");
  CHECK (succeeds (pid));
  check_read ("hello\n");
}

/* The descriptor that other threads use while one closes and reopens it */
static int reopened;
static volatile bool stop;

static void *
read_reopened (void *unused UNUSED)
{
  char text[10];
  while (!stop)
    {
      (void) !read (reopened, text, sizeof text);
    }
  return NULL;
}

static void *
write_reopened (void *unused UNUSED)
{
  while (!stop)
    {
      (void) !write (reopened, "x", 1);
    }
  return NULL;
}

static void *
poll_reopened (void *unused UNUSED)
{
  while (!stop)
    {
      poll_one (reopened, POLLIN | POLLOUT, 1);
    }
  return NULL;
}

static void *
change_reopened (void *unused UNUSED)
{
  struct termios t;
  struct winsize size;
  while (!stop)
    {
      if (tcgetattr (reopened, &t) == 0)
	{
	  tcsetattr (reopened, TCSANOW, &t);
	}
      ioctl (reopened, TIOCGWINSZ, &size);
    }
  return NULL;
}

/* Close and reopen the console for some seconds, while two other threads call
   use(). */
static void
reopen (void *use)
{
  pthread_t threads[2];
  leave_console ();
  reopened = open_tty (O_NONBLOCK);
  for (int i = 0; i < 2; i++)
    {
      threads[i] = start_thread (use, NULL);
    }
  double end = now () + 1500;
  for (int i = 0; now () < end; i++)
    {
      spin_ms (i % 4 * 0.3);
      CHECK (close (reopened) == 0);
      CHECK (open_tty (O_NONBLOCK) == reopened);
    }
  stop = true;
  for (int i = 0; i < 2; i++)
    {
      CHECK (ends (threads[i], 10000));
    }
}

/* Check that a console works while the threads of a process use a descriptor of
   it that another thread closes and reopens. */
static void
check_reopening (void *(*use) (void *))
{
  int status;
  strcpy (tty, ttyname (0));
  pid_t pid = start_child (reopen, use);
  while (waitpid (pid, &status, WNOHANG) == 0)
    {
      use_console (NULL);
    }
  CHECK (status == 0);
  use_console (NULL);
}

CONSOLE (RARE, reopen_during_read, 30,
	 "a thread can close and reopen a console while others read")
{
  check_reopening (read_reopened);
}

CONSOLE (RARE, reopen_during_write, 30,
	 "a thread can close and reopen a console while others write")
{
  check_reopening (write_reopened);
}

CONSOLE (RARE, reopen_during_poll, 30,
	 "a thread can close and reopen a console while others poll")
{
  check_reopening (poll_reopened);
}

CONSOLE (RARE, reopen_during_ioctl, 30,
	 "a thread can close and reopen a console while others change it")
{
  check_reopening (change_reopened);
}

static void *
open_and_close (void *unused UNUSED)
{
  struct termios t;
  char c;
  for (double end = now () + 1500; now () < end;)
    {
      int fd = open_tty (O_NONBLOCK);
      CHECK (tcgetattr (fd, &t) == 0);
      CHECK (write (fd, "x", 1) == 1);
      CHECK (read (fd, &c, 1) == -1 && errno == EAGAIN);
      CHECK (close (fd) == 0);
    }
  return NULL;
}

static void
open_in_threads (void *unused UNUSED)
{
  pthread_t threads[3];
  leave_console ();
  for (int i = 0; i < 3; i++)
    {
      threads[i] = start_thread (open_and_close, NULL);
    }
  for (int i = 0; i < 3; i++)
    {
      CHECK (ends (threads[i], 10000));
    }
}

CONSOLE (RARE, open_in_threads, 30,
	 "threads can open and close the same console at the same time")
{
  strcpy (tty, ttyname (0));
  CHECK (succeeds (start_child (open_in_threads, NULL)));
  use_console (NULL);
}

/* Write to the console until this process is killed. */
static void
write_forever (void *unused UNUSED)
{
  static char text[1000000];
  memset (text, 'x', sizeof text);
  while (true)
    {
      CHECK (write (1, text, sizeof text) == sizeof text);
    }
}

/* End a process as the Task Manager does. */
static void
terminate (pid_t pid)
{
  DWORD id = cygwin_internal (CW_CYGWIN_PID_TO_WINPID, pid);
  HANDLE process = OpenProcess (PROCESS_TERMINATE, FALSE, id);
  CHECK (TerminateProcess (process, 1));
  CloseHandle (process);
  CHECK (waitpid (pid, NULL, 0) == pid);
}

static void
use_console_in_child (void *unused UNUSED)
{
  CHECK (succeeds (start_child (use_console, NULL)));
}

CONSOLE (FIX, killed_writer, 30,
	 "children don't keep the lock of a program killed during write()")
{
  pid_t writer = start_child (write_forever, NULL);
  sleep_ms (200);
  terminate (writer);
  CHECK (succeeds (start_child (use_console_in_child, NULL)));
}

static void *
write_text (void *unused UNUSED)
{
  static char text[20000];
  memset (text, 'x', sizeof text);
  while (!stop)
    {
      CHECK (write (1, text, sizeof text) == sizeof text);
    }
  return NULL;
}

CONSOLE (RARE, change_during_write, 30,
	 "tcsetattr() and write() don't wait for each other forever")
{
  struct termios t;
  DWORD mode;
  HANDLE keyboard = GetStdHandle (STD_INPUT_HANDLE);
  CHECK (tcgetattr (0, &t) == 0);
  /* In this mode of the cursor keys, tcsetattr() also writes to the console, if
     a Windows program has changed the console's mode before. */
  CHECK (write (1, "\033[?1h", 5) == 5);
  pthread_t thread = start_thread (write_text, NULL);
  for (double end = now () + 1000; now () < end;)
    {
      CHECK (GetConsoleMode (keyboard, &mode));
      CHECK (SetConsoleMode (keyboard, mode & ~ENABLE_VIRTUAL_TERMINAL_INPUT));
      CHECK (tcsetattr (0, TCSANOW, &t) == 0);
    }
  stop = true;
  CHECK (ends (thread, 10000));
}

/* Leave our console, if we have one, and join the one of another process. */
static void
attach (DWORD process)
{
  FreeConsole ();
  /* This fails sometimes, e.g. if the console is new. */
  while (!AttachConsole (process))
    {
      sleep_ms (2);
    }
}

NTSTATUS NTAPI NtCompareObjects (HANDLE, HANDLE);

static void
keep_standard_handle (void *unused UNUSED)
{
  HANDLE copy, process = GetCurrentProcess ();
  leave_console ();
  attach (ATTACH_PARENT_PROCESS);
  HANDLE keyboard = open_keyboard ();
  CHECK (SetStdHandle (STD_INPUT_HANDLE, keyboard));
  CHECK (DuplicateHandle (process, keyboard, process, &copy, 0, FALSE,
			  DUPLICATE_SAME_ACCESS));
  open_tty (0);
  /* If it had been closed, it would be invalid or something else by now. */
  CHECK (NtCompareObjects (keyboard, copy) == 0);
}

/* If Windows has made the standard handles of a program, FreeConsole() closes
   them.  If open() had closed one before, that would close another handle, e.g.
   a mutex. */
CONSOLE (FIX, keep_standard_handle, 30,
	 "open() doesn't close the standard input of Windows programs")
{
  strcpy (tty, ttyname (0));
  CHECK (succeeds (start_child (keep_standard_handle, NULL)));
}

/* Count how often a character is at the start of the screen of a console. */
static int
count_on_screen (struct console console, char c)
{
  char text[1000];
  DWORD size;
  int count = 0;
  attach (GetProcessId (console.owner));
  HANDLE screen = CreateFileA ("CONOUT$", GENERIC_READ | GENERIC_WRITE,
			       FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
			       OPEN_EXISTING, 0, NULL);
  CHECK (ReadConsoleOutputCharacterA (screen, text, sizeof text,
				      (COORD) { 0, 0 }, &size));
  CloseHandle (screen);
  attach (ATTACH_PARENT_PROCESS);
  for (DWORD i = 0; i < size; i++)
    {
      count += text[i] == c;
    }
  return count;
}

CONSOLE (TEST, other_console, 30, "a program can also use another console")
{
  struct console other = start_console (stay);
  int fd = open (other.name, O_RDWR | O_NOCTTY);
  CHECK (fd >= 0);
  strcpy (tty, ttyname (0));
  CHECK (strcmp (ttyname (fd), tty) != 0);
  CHECK (write (fd, "xxx", 3) == 3);
  use_console (NULL);
  type ("hello\r");
  check_read ("hello\n");
  CHECK (count_on_screen (other, 'x') == 3);
  CHECK (close (fd) == 0);
  use_console (NULL);
}

static struct console consoles[2];

static void *
open_and_write (void *number)
{
  double end = now () + 500;
  do
    {
      int fd = open (consoles[(intptr_t) number].name, O_RDWR | O_NOCTTY);
      CHECK (fd >= 0);
      CHECK (write (fd, number ? "1" : "0", 1) == 1);
      CHECK (close (fd) == 0);
    }
  while (now () < end);
  return NULL;
}

static void
open_two_consoles (void)
{
  pthread_t threads[2];
  for (intptr_t i = 0; i < 2; i++)
    {
      threads[i] = start_thread (open_and_write, (void *) i);
    }
  for (int i = 0; i < 2; i++)
    {
      CHECK (ends (threads[i], 20000));
    }
}

static void
leave_and_open_two (void *unused UNUSED)
{
  leave_console ();
  open_two_consoles ();
}

/* Windows lets a process have only one console at a time. */
CONSOLE (RARE, two_consoles, 60,
	 "threads can open different consoles at the same time")
{
  for (int i = 0; i < 2; i++)
    {
      consoles[i] = start_console (stay);
    }
  open_two_consoles ();
  use_console (NULL);
  CHECK (succeeds (start_child (leave_and_open_two, NULL)));
  for (int i = 0; i < 2; i++)
    {
      CHECK (count_on_screen (consoles[i], '0' + i) > 0);
      CHECK (count_on_screen (consoles[i], '1' - i) == 0);
    }
}

static void
open_other_often (void *name)
{
  for (double end = now () + 1000; now () < end;)
    {
      int fd = open (name, O_RDWR | O_NOCTTY);
      CHECK (fd >= 0);
      CHECK (write (fd, "x", 1) == 1);
      CHECK (close (fd) == 0);
      use_console (NULL);
    }
}

CONSOLE (RARE, many_processes, 60,
	 "many processes can open another console at the same time")
{
  pid_t pids[16];
  struct console other = start_console (stay);
  for (int i = 0; i < 16; i++)
    {
      pids[i] = start_child (open_other_often, other.name);
    }
  for (int i = 0; i < 16; i++)
    {
      CHECK (succeeds (pids[i]));
    }
}

static BOOL (WINAPI *attach_console) (DWORD);

/* Fail each other time, as AttachConsole() does now and then on busy
   machines. */
static BOOL WINAPI
attach_sometimes (DWORD process)
{
  static int calls;
  if (calls++ % 2 == 0)
    {
      SetLastError (ERROR_INVALID_FUNCTION);
      return FALSE;
    }
  return attach_console (process);
}

CONSOLE (FIX, attach_again, 30, "open() tries again if Windows says so")
{
  /* mov $attach_sometimes, %rax; jmp *%rax */
  unsigned char jump[12] = { 0x48, 0xb8, [10] = 0xff, 0xe0 };
  void *target = attach_sometimes;
  DWORD protection;
  struct console other = start_console (stay);

  /* The function in kernel32.dll only calls the one in kernelbase.dll, so
     replace the former. */
  void *stub = GetProcAddress (GetModuleHandleA ("kernel32"), "AttachConsole");
  attach_console = (void *) GetProcAddress (GetModuleHandleA ("kernelbase"),
					    "AttachConsole");
  CHECK (attach_console && stub && stub != (void *) attach_console);
  CHECK (VirtualProtect (stub, sizeof jump, PAGE_EXECUTE_READWRITE,
			 &protection));
  memcpy (jump + 2, &target, sizeof target);
  memcpy (stub, jump, sizeof jump);

  int fd = open (other.name, O_RDWR | O_NOCTTY);
  CHECK (fd >= 0);
  use_console (NULL);
}

static void *
read_char (void *fd)
{
  char c;
  (void) !read (*(int *) fd, &c, 1);
  return NULL;
}

CONSOLE (TEST, close_after_cancel, 30,
	 "a closed console can end, also after pthread_cancel() during read()")
{
  struct console other = start_console (stay);
  attach (GetProcessId (other.owner));
  HWND window = GetConsoleWindow ();
  attach (ATTACH_PARENT_PROCESS);
  CHECK (IsWindow (window));

  int fd = open (other.name, O_RDWR | O_NOCTTY);
  CHECK (fd >= 0);
  pthread_t thread = start_thread (read_char, &fd);
  CHECK (!ends (thread, 200));
  CHECK (pthread_cancel (thread) == 0);
  CHECK (ends (thread, 10000));

  /* Now the window would stay open as long as we had a handle of it. */
  CHECK (close (fd) == 0);
  CHECK (TerminateProcess (other.owner, 0));
  while (IsWindow (window))
    {
      sleep_ms (10);
    }
}

CONSOLE (TEST, next_console, 30,
	 "a program can use a console with the number of an earlier one")
{
  bool used[128] = { false }, again = false;
  /* If this process still used an earlier console somehow, its number would
     never be free again. */
  while (!again)
    {
      struct console other = start_console (stay);
      char name[20] = "";
      int number;
      CHECK (readlink (other.name, name, sizeof name - 1) > 0);
      CHECK (sscanf (name, "/dev/cons%d", &number) == 1 && number < 128);
      again = used[number];
      used[number] = true;
      int fd = open (other.name, O_RDWR | O_NOCTTY);
      CHECK (fd >= 0);
      CHECK (write (fd, "xxx", 3) == 3);
      CHECK (count_on_screen (other, 'x') == 3);
      CHECK (close (fd) == 0);
      CHECK (TerminateProcess (other.owner, 0));
      CHECK (WaitForSingleObject (other.owner, INFINITE) == WAIT_OBJECT_0);
    }
}

/* The first process in a console, which leaves it, but still has it open */
static void
leave_and_stay (void)
{
  CHECK (FreeConsole ());
  CHECK (close (creat ("left", 0600)) == 0);
  pause ();
}

static void *
open_own_console (void *unused UNUSED)
{
  CHECK (close (open_tty (0)) == 0);
  return NULL;
}

CONSOLE (TEST, open_fails, 30, "open() fails if there is no such console")
{
  struct console other = start_console (leave_and_stay);
  strcpy (tty, ttyname (0));
  while (access ("left", F_OK) != 0)
    {
      sleep_ms (5);
    }
  CHECK (open (other.name, O_RDWR | O_NOCTTY) == -1);
  CHECK (open ("/dev/cons100", O_RDWR | O_NOCTTY) == -1);
  CHECK (ends (start_thread (open_own_console, NULL), 10000));
  use_console (NULL);
}

static void
use_dev_tty (void *unused UNUSED)
{
  CHECK (close (0) == 0);
  CHECK (close (1) == 0);
  CHECK (open ("/dev/tty", O_RDWR) == 0);
  CHECK (dup (0) == 1);
  use_console (NULL);
}

CONSOLE (TEST, dev_tty, 30, "/dev/tty works after all descriptors were closed")
{
  CHECK (succeeds (start_child (use_dev_tty, NULL)));
  use_console (NULL);
}

CONSOLE (TEST, exec, 30, "a program that this one starts can use the console")
{
  type ("hello\r");
  CHECK (system ("read line && test $line = hello && echo ok > /dev/tty") == 0);
  use_console (NULL);
}

CONSOLE (TEST, windows_program, 30,
	 "a Windows program doesn't change the mode of the cursor keys")
{
  make_raw ();
  CHECK (write (1, "\033[?1h", 5) == 5);
  press (0, VK_UP);
  check_read ("\033OA");
  CHECK (system ("$SYSTEMROOT/System32/cmd.exe /c ver") == 0);
  press (0, VK_UP);
  check_read ("\033OA");
}

static void *
poll_until_replaced (void *fd)
{
  CHECK (poll_one (*(int *) fd, POLLIN, -1) == POLLIN);
  return NULL;
}

CONSOLE (FIX, replace_during_poll, 30,
	 "poll() goes on with the file that replaces a console")
{
  int fds[2];
  CHECK (pipe (fds) == 0);
  CHECK (write (fds[1], "x", 1) == 1);
  int fd = dup (0);
  CHECK (fd >= 0);
  pthread_t thread = start_thread (poll_until_replaced, &fd);
  CHECK (!ends (thread, 200));
  CHECK (dup2 (fds[0], fd) == fd);
  CHECK (ends (thread, 10000));
}

CONSOLE (FIX, signal_during_poll, 30, "poll() returns EINTR after Ctrl+C")
{
  struct pollfd p = { 0, POLLIN, 0 };
  CHECK (signal (SIGINT, count_signal) != SIG_ERR);
  for (int i = 1; i <= 100; i++)
    {
      type ("\003");
      while (signals < i)
	{
	  int res = poll (&p, 1, 0);
	  CHECK (res == 0 || (res < 0 && errno == EINTR));
	}
    }
}
#endif
