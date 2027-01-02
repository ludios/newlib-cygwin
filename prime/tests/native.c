/* native.c: test Windows programs in pseudo terminals

   If the terminal tells where its cursor is, Cygwin runs them in a pseudo
   console of Windows, which translates between console and terminal.
   Otherwise, they get pipes.  Their input has a pipe of its own ("nat pipe"),
   and Cygwin passes on what is typed to whoever seems to read. */

#include "terminal.h"

#ifdef __CYGWIN__
#include <locale.h>
#include <process.h>
#include <stdarg.h>

/* This process is a terminal, or some. */
struct terminal
{
  int master;
  pid_t program;
  int may_end[2];	/* A pipe that tells the program to end */
  bool pcon;		/* Is there a pseudo console? */
  int questions;	/* How often it was asked where the cursor is */
  const char *typed;	/* What is typed right after the first answer */
  char output[200000];
  size_t length;	/* of the output */
  size_t answered;	/* Up to here, all questions are answered. */
  size_t seen;		/* Up to here, expect() has looked. */
};

static struct terminal terminal;

static void
write_keys (struct terminal *t, const char *keys)
{
  ssize_t length = strlen (keys);
  CHECK (write (t->master, keys, length) == length);
}

/* Let the Windows programs of this process use a pseudo console, or not. */
static void
set_mode (bool pcon)
{
  CHECK (setenv ("TERM", "xterm", 1) == 0);
  CHECK (setenv ("CYGWIN", pcon ? "nodisable_pcon" : "disable_pcon", 1) == 0);
}

/* Run program() in a new terminal.  It stays there until finish(), because
   Cygwin doesn't wait for long until the last output of Windows programs has
   arrived.  On a busy machine, some would get lost. */
static void
start_terminal (struct terminal *t, void (*program) (void), bool pcon)
{
  *t = (struct terminal) { .pcon = pcon };
  CHECK (pipe2 (t->may_end, O_CLOEXEC) == 0);
  t->program = forkpty (&t->master, NULL, NULL, NULL);
  CHECK (t->program >= 0);
  if (t->program == 0)
    {
      slave = 0;
      allow_input (slave);
      set_mode (pcon);
      program ();
      CHECK (read (t->may_end[0], &(char) { 0 }, 1) == 1);
      exit (0);
    }
}

static void __attribute__ ((noreturn))
fail (const struct terminal *t, const char *text)
{
  fprintf (stderr, "        waited for \"%s\", got \"", text);
  for (size_t i = t->seen; i < t->length; i++)
    {
      unsigned char c = t->output[i];
      fprintf (stderr, c < ' ' ? "\\%o" : "%c", c);
    }
  fprintf (stderr, "\"\n");
  _exit (FAILED);
}

/* Answer the questions of the pseudo console. */
static void
answer_questions (struct terminal *t)
{
  char *question;
  while ((question = strstr (t->output + t->answered, "\033[")))
    {
      if (strncmp (question, "\033[6n", 4) == 0)
	{
	  char keys[100];
	  snprintf (keys, sizeof keys, "\033[1;1R%s",
		    t->questions == 0 && t->typed ? t->typed : "");
	  write_keys (t, keys);
	  t->questions++;
	}
      else if (strncmp (question, "\033[c", 3) == 0)
	{
	  write_keys (t, "\033[?1;2c");
	}
      else if (strlen (question) < 4)
	{
	  break;	/* The rest will come. */
	}
      t->answered = question + 2 - t->output;
    }
}

/* Wait until the terminal has got this text. */
static void
expect (struct terminal *t, const char *text)
{
  char *found;
  while (!(found = strstr (t->output + t->seen, text)))
    {
      ssize_t n;
      if (t->length > sizeof t->output / 2)
	{
	  /* The program writes without end.  Keep only the last bytes. */
	  memmove (t->output, t->output + t->length - 100, 101);
	  t->length = 100;
	  t->answered = t->seen = 0;
	}
      if (!readable (t->master, 20000)
	  || (n = read (t->master, t->output + t->length,
			sizeof t->output - 1 - t->length)) <= 0)
	{
	  fail (t, text);
	}
      t->length += n;
      t->output[t->length] = '\0';
      answer_questions (t);
    }
  t->seen = found + strlen (text) - t->output;
}

/* Does Cygwin send all keys to the Cygwin programs, because one of them reads?
   Programs that end early must not leave it like that. */
static bool
is_masked (int pty)
{
  HANDLE event = open_shared (NtOpenEvent, "cygtty.slave_reading", pty);
  if (event)
    {
      CloseHandle (event);
    }
  return event != NULL;
}

/* Check that nobody has left behind a lock of the pty. */
static void *
check_unlocked (void *terminal)
{
  static const char *const names[] = { "cygtty.output.mutex",
    "cygtty.input.mutex", "cygtty.pipe_sw.mutex", "cygtty.attach.mutex" };
  int pty = pty_number (((struct terminal *) terminal)->master);

  for (size_t i = 0; i < sizeof names / sizeof *names; i++)
    {
      HANDLE mutex = open_shared (NtOpenMutant, names[i], pty);
      /* That one only exists while somebody uses it. */
      CHECK (mutex || strcmp (names[i], "cygtty.attach.mutex") == 0);
      if (mutex)
	{
	  CHECK (WaitForSingleObject (mutex, 10000) == WAIT_OBJECT_0);
	  ReleaseMutex (mutex);
	  CloseHandle (mutex);
	}
    }
  CHECK (!is_masked (pty));
  return NULL;
}

/* Wait until the program has ended. */
static void
finish (struct terminal *t)
{
  CHECK (write (t->may_end[1], "", 1) == 1);
  CHECK (succeeds (t->program));
  CHECK (close (t->may_end[0]) == 0);
  CHECK (close (t->may_end[1]) == 0);
  /* In a new thread, because this one might own a lock.  Not in a child:  With
     an official DLL, fork() can fail here, see fork_in_terminal. */
  CHECK (ends (start_thread (check_unlocked, t), 60000));
  /* Cygwin has asked once, and the pseudo console, too.  There is none if the
     answer took too long. */
  CHECK_SPEED (t->pcon ? t->questions >= 2 : t->questions == 0);
  CHECK (close (t->master) == 0);
}

/* Run program() in a terminal, first without a pseudo console, then with one.
   The strings are in turns what to wait for, and what to type then. */
static void __attribute__ ((sentinel))
talk (void (*program) (void), ...)
{
  for (int pcon = 0; pcon < 2; pcon++)
    {
      va_list strings;
      const char *text;

      start_terminal (&terminal, program, pcon);
      va_start (strings, program);
      for (bool type = false; (text = va_arg (strings, const char *));
	   type = !type)
	{
	  (type ? write_keys : expect) (&terminal, text);
	}
      va_end (strings);
      finish (&terminal);
    }
}

/* ---- Programs in the terminal ---- */

/* Tell the terminal something, e.g. that it's time to type. */
static void
say (const char *text)
{
  CHECK (write (1, text, strlen (text)) == (ssize_t) strlen (text));
}

/* Start a Windows program.  cmd.exe can do all that the tests need.  A job has
   a process group of its own, in the foreground. */
static pid_t
start (bool job, const char *command)
{
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      if (job)
	{
	  CHECK (signal (SIGTTOU, SIG_IGN) != SIG_ERR);
	  CHECK (setpgid (0, 0) == 0);
	  CHECK (tcsetpgrp (0, getpid ()) == 0);
	}
      execl (getenv ("COMSPEC"), "cmd.exe", "/v:on", "/c", command, NULL);
      _exit (FAILED);
    }
  return pid;
}

static pid_t
start_cmd (const char *command)
{
  return start (false, command);
}

static pid_t
start_job (const char *command)
{
  return start (true, command);
}

static void
run_cmd (const char *command)
{
  pid_t pid = start_cmd (command);
  CHECK (waitpid (pid, NULL, 0) == pid);
}

#define READ_LINE "set /p x=ready& echo got=!x!"

static void
read_line_in_cmd (void)
{
  run_cmd (READ_LINE);
}

/* Read a line with Cygwin's read(). */
static void
read_line (void)
{
  char line[100] = "own=";
  ssize_t n = read (0, line + 4, sizeof line - 5);
  CHECK (n > 0);
  say (line);
}

/* ---- Keyboard input ---- */

/* What a Cygwin program does before it starts a Windows program */
static void (*prepare) (void);

static void
prepare_and_read_line (void)
{
  prepare ();
  read_line_in_cmd ();
}

/* Check that a Windows program gets what is typed. */
static void
check_keyboard (void (*do_before) (void))
{
  prepare = do_before;
  talk (prepare_and_read_line, "ready", "hello\r", "got=hello", NULL);
}

/* Look for input first, as a shell does. */
static void
read_first (void)
{
  char line[100];
  set_nonblocking (0, true);
  CHECK (read (0, line, sizeof line) == -1 && errno == EAGAIN);
  set_nonblocking (0, false);
  CHECK (!readable (0, 10));
}

TEST (keyboard, 40, "a Windows program gets keyboard input")
{
  check_keyboard (read_first);
}

/* Wait for input on one descriptor of the terminal, and for space for output on
   another, as ssh does. */
static void
select_both (void)
{
  fd_set in, out;
  struct timeval timeout = { 0, 50000 };

  FD_ZERO (&in);
  FD_ZERO (&out);
  FD_SET (0, &in);
  FD_SET (1, &out);
  CHECK (select (2, &in, &out, NULL, &timeout) == 1);
}

FIX (keyboard_after_select, 40, "a Windows program gets input after select()")
{
  check_keyboard (select_both);
}

FIX (keyboard_after_cancel, 40,
     "a Windows program gets input after a cancelled read()")
{
  check_keyboard (cancel_read);
}

/* Leave read(), as dash does after Ctrl+C at its prompt. */
static void
jump_out_of_read (void)
{
  if (sigsetjmp (jump_target, 1) == 0)
    {
      set_alarm (jump, 0, 100, 0);
      read_line ();
    }
}

FIX (keyboard_after_jump, 40,
     "a Windows program gets input after siglongjmp() out of read()")
{
  check_keyboard (jump_out_of_read);
}

static void
jump_out_of_poll (void)
{
  if (sigsetjmp (jump_target, 1) == 0)
    {
      set_alarm (jump, 0, 100, 0);
      readable (0, -1);
    }
}

TEST (keyboard_after_poll_jump, 40,
      "a Windows program gets input after siglongjmp() out of poll()")
{
  check_keyboard (jump_out_of_poll);
}

static void
do_nothing (int signal UNUSED)
{
}

static void
interrupt_read (void)
{
  char c;
  set_alarm (do_nothing, 0, 100, 100);
  CHECK (read (0, &c, 1) == -1 && errno == EINTR);
  alarm (0);
}

TEST (keyboard_after_signal, 40,
      "a Windows program gets input after read() has failed with EINTR")
{
  check_keyboard (interrupt_read);
}

static int copy;

static void *
poll_copy (void *unused UNUSED)
{
  poll_one (copy, POLLIN, 3000);
  return NULL;
}

/* Close a descriptor of the terminal while poll() waits for it. */
static void
close_during_poll (void)
{
  copy = dup (0);
  pthread_t thread = start_thread (poll_copy, NULL);
  sleep_ms (100);
  CHECK (close (copy) == 0);
  CHECK (ends (thread, 10000));
}

RARE (keyboard_after_close, 40,
     "a Windows program gets input after close() during poll()")
{
  check_keyboard (close_during_poll);
}

TEST (backspace, 40, "a pseudo console understands Ctrl+H")
{
  start_terminal (&terminal, read_line_in_cmd, true);
  expect (&terminal, "ready");
  write_keys (&terminal, "help\blo\r");
  expect (&terminal, "got=hello");
  finish (&terminal);
}

/* Read 1000 lines, and print the last one. */
static void
read_1000_lines (void)
{
  run_cmd ("echo ready& (for /l %i in (1,1,1000) do @set /p x=)& "
	   "echo got=!x!");
}

static void
read_1000_lines_in_cp1252 (void)
{
  CHECK (setlocale (LC_ALL, "en_US.CP1252"));
  read_1000_lines ();
}

static void *
write_all_keys (void *keys)
{
  write_keys (&terminal, keys);
  return NULL;
}

FIX (large_paste, 60, "a pseudo console gets all that is pasted at once")
{
  static char keys[60000];
  for (int i = 0; i < 2; i++)
    {
      /* In CP1252, \x80 is the euro sign, which needs 3 bytes in UTF-8. */
      memset (keys, i == 0 ? 'z' : '\x80', sizeof keys);
      for (size_t j = 59; j < sizeof keys; j += 60)
	{
	  keys[j] = '\r';
	}
      strcpy (keys + sizeof keys - 60, "end\r");
      start_terminal (&terminal,
		      i == 0 ? read_1000_lines : read_1000_lines_in_cp1252,
		      true);
      expect (&terminal, "ready");
      pthread_t thread = start_thread (write_all_keys, keys);
      expect (&terminal, "got=end");
      CHECK (ends (thread, 10000));
      finish (&terminal);
    }
}

/* Check what a Windows program gets that is typed while it starts. */

static void
wait_and_read_line (void)
{
  say ("started");
  sleep_ms (200);
  read_line_in_cmd ();
}

TEST (typed_before, 40, "a Windows program gets what is typed before it starts")
{
  talk (wait_and_read_line, "started", "hello\r", "got=hello", NULL);
}

static void
read_two_lines (void)
{
  read_line_in_cmd ();
  read_line ();
}

TEST (typed_ahead, 40,
      "the next program gets what a Windows program didn't read")
{
  talk (read_two_lines, "ready", "hello\rmore\r", "got=hello", "", "own=more",
	NULL);
}

/* Write so much that the program only just gets rid of it while the terminal
   doesn't read: less than two pipes of 128 KB and a buffer of 32 KB. */
static void
write_file (void)
{
  FILE *f = fopen ("file", "w");
  CHECK (f);
  for (int i = 0; i < 5000; i++)
    {
      fprintf (f, "%048d\r\n", i);
    }
  CHECK (fclose (f) == 0);
}

static void
fill_and_read_line (void)
{
  write_file ();
  run_cmd ("echo ready& type file");
  read_line ();
}

FIX (key_while_ending, 60,
     "a terminal can write a key before it reads the end of the output")
{
  for (int pcon = 0; pcon < 2; pcon++)
    {
      start_terminal (&terminal, fill_and_read_line, pcon);
      expect (&terminal, "ready");
      write_keys (&terminal, "mo");
      sleep_ms (1000);	/* Now Cygwin moves these keys to the next program. */
      CHECK (ends (start_thread (write_all_keys, "re\r"), 10000));
      expect (&terminal, "own=more");
      finish (&terminal);
    }
}

static void
fill_flush_and_read_line (void)
{
  write_file ();
  run_cmd ("echo ready& type file");
  CHECK (tcflush (0, TCIFLUSH) == 0);
  say ("flushed");
  read_line ();
}

FIX (flush_typed_ahead, 60,
     "tcflush() discards what a Windows program didn't read")
{
  for (int pcon = 0; pcon < 2; pcon++)
    {
      start_terminal (&terminal, fill_flush_and_read_line, pcon);
      expect (&terminal, "ready");
      write_keys (&terminal, "old\r");
      sleep_ms (2000);	/* The terminal doesn't read until tcflush() ends. */
      expect (&terminal, "flushed");
      write_keys (&terminal, "new\r");
      expect (&terminal, "own=new");
      finish (&terminal);
    }
}

/* Wait until somebody has created the file "go". */
static void
wait_for_file (void)
{
  while (access ("go", F_OK) != 0)
    {
      sleep_ms (1);
    }
}

static void
fill_and_start_cmd (void)
{
  static char output[10000];
  memset (output, 'o', sizeof output);
  set_nonblocking (1, true);
  while (write (1, output, sizeof output) > 0)
    {
    }
  set_nonblocking (1, false);
  CHECK (creat ("go", 0600) >= 0);
  run_cmd ("echo two");
}

FIX (key_while_starting, 40,
     "a terminal can write a key before a Windows program asks for the cursor")
{
  start_terminal (&terminal, fill_and_start_cmd, true);
  wait_for_file ();
  sleep_ms (2000);	/* Now Cygwin waits for space for its question. */
  CHECK (ends (start_thread (write_all_keys, "k"), 10000));
  expect (&terminal, "two");
  finish (&terminal);
}

/* Read a line while a Windows program waits for one, too. */
static void
read_line_meanwhile (void)
{
  pid_t cmd = start_cmd (READ_LINE);
  wait_for_file ();
  read_line ();
  CHECK (waitpid (cmd, NULL, 0) == cmd);
}

TEST (cygwin_program_reads, 40,
      "a Cygwin program gets input although a Windows program runs")
{
  for (int pcon = 0; pcon < 2; pcon++)
    {
      start_terminal (&terminal, read_line_meanwhile, pcon);
      expect (&terminal, "ready");
      CHECK (creat ("go", 0600) >= 0);
      while (!is_masked (pty_number (terminal.master)))
	{
	  sleep_ms (1);
	}
      write_keys (&terminal, "first\r");
      expect (&terminal, "own=first");
      write_keys (&terminal, "hello\r");
      expect (&terminal, "got=hello");
      finish (&terminal);
      CHECK (unlink ("go") == 0);
    }
}

/* Be a shell, whose only job reads a line first in the background, then in the
   foreground. */
static void
job_control (void)
{
  CHECK (signal (SIGTTOU, SIG_IGN) != SIG_ERR);
  pid_t job = start_job (READ_LINE);
  wait_for_file ();
  CHECK (tcsetpgrp (0, getpid ()) == 0);
  say ("shell");
  read_line ();
  CHECK (tcsetpgrp (0, job) == 0);
  say ("job");
  CHECK (waitpid (job, NULL, 0) == job);
  CHECK (tcsetpgrp (0, getpid ()) == 0);
  read_line ();
}

TEST (job_control, 40, "a shell can move a Windows program to the background")
{
  for (int pcon = 0; pcon < 2; pcon++)
    {
      start_terminal (&terminal, job_control, pcon);
      expect (&terminal, "ready");
      CHECK (creat ("go", 0600) >= 0);
      expect (&terminal, "shell");
      write_keys (&terminal, "one\r");
      expect (&terminal, "own=one");
      expect (&terminal, "job");
      write_keys (&terminal, "two\r");
      expect (&terminal, "got=two");
      write_keys (&terminal, "three\r");
      expect (&terminal, "own=three");
      finish (&terminal);
      CHECK (unlink ("go") == 0);
    }
}

static void
run_two (void)
{
  pid_t first = start_cmd (READ_LINE);
  pid_t second = start_cmd ("for /l %i in () do @if exist go "
			    "(set /p x=second& echo got=!x!& exit)");
  CHECK (waitpid (first, NULL, 0) == first);
  CHECK (creat ("go", 0600) >= 0);
  CHECK (waitpid (second, NULL, 0) == second);
}

TEST (two_programs, 40, "a Windows program gets input after another has ended")
{
  for (int pcon = 0; pcon < 2; pcon++)
    {
      start_terminal (&terminal, run_two, pcon);
      expect (&terminal, "ready");
      write_keys (&terminal, "one\r");
      expect (&terminal, "got=one");
      expect (&terminal, "second");
      write_keys (&terminal, "two\r");
      expect (&terminal, "got=two");
      finish (&terminal);
      CHECK (unlink ("go") == 0);
    }
}

static void
run_another (void)
{
  pid_t first = start_cmd (READ_LINE);
  wait_for_file ();
  run_cmd ("echo another");
  CHECK (waitpid (first, NULL, 0) == first);
}

TEST (another_program, 40,
      "a Windows program gets input after another has come and gone")
{
  for (int pcon = 0; pcon < 2; pcon++)
    {
      start_terminal (&terminal, run_another, pcon);
      expect (&terminal, "ready");
      CHECK (creat ("go", 0600) >= 0);
      expect (&terminal, "another");
      write_keys (&terminal, "hello\r");
      expect (&terminal, "got=hello");
      finish (&terminal);
      CHECK (unlink ("go") == 0);
    }
}

static void
run_shell_in_cmd (void)
{
  FILE *f = fopen ("script", "w");
  CHECK (f);
  CHECK (fputs ("echo ready; read x; echo got=$x", f) >= 0);
  CHECK (fclose (f) == 0);
  run_cmd ("sh script");
}

TEST (cygwin_program_in_cmd, 40,
      "a Cygwin program gets input if a Windows program started it")
{
  talk (run_shell_in_cmd, "ready", "hello\r", "got=hello", NULL);
}

/* Start a Windows program with CreateProcess(), as a debugger does.  Cygwin
   looks after that only if this program was started with exec(). */
static void __attribute__ ((constructor))
run_as_debugger (void)
{
  if (getenv ("TEST_DEBUGGER"))
    {
      char command[] = "cmd.exe /v:on /c " READ_LINE;
      STARTUPINFOA startup = { .cb = sizeof startup,
	.dwFlags = STARTF_USESTDHANDLES,
	.hStdInput = GetStdHandle (STD_INPUT_HANDLE),
	.hStdOutput = GetStdHandle (STD_OUTPUT_HANDLE),
	.hStdError = GetStdHandle (STD_ERROR_HANDLE) };
      PROCESS_INFORMATION process;
      CHECK (CreateProcessA (getenv ("COMSPEC"), command, NULL, NULL, TRUE, 0,
			     NULL, NULL, &startup, &process));
      CHECK (WaitForSingleObject (process.hProcess, INFINITE) == WAIT_OBJECT_0);
      read_line ();
      read_line ();	/* Don't end before all output has arrived. */
      _exit (0);
    }
}

static void
run_debugger (void)
{
  CHECK (setenv ("TEST_DEBUGGER", "1", 1) == 0);
  execl ("/proc/self/exe", "native", NULL);
  CHECK (!"execl()");
}

TEST (keyboard_of_debugger, 40,
      "a debugger and its Windows program get input")
{
  talk (run_debugger, "ready", "hello\r", "got=hello", "more\r", "own=more",
	"\r", NULL);
}

static void *
spawn_cmd (void *unused UNUSED)
{
  CHECK (spawnl (_P_WAIT, getenv ("COMSPEC"), "cmd.exe", "/v:on", "/c",
		 READ_LINE, NULL) == 0);
  return NULL;
}

/* Be a terminal, and start a Windows program in it. */
static void
be_own_terminal (void *pcon)
{
  setsid ();
  open_pty ();
  terminal = (struct terminal) { .master = master, .pcon = *(bool *) pcon };
  CHECK (ioctl (slave, TIOCSCTTY, 0) == 0);
  CHECK (dup2 (slave, 0) == 0 && dup2 (slave, 1) == 1);
  set_mode (terminal.pcon);
  pthread_t thread = start_thread (spawn_cmd, NULL);
  expect (&terminal, "ready");
  write_keys (&terminal, "hello\r");
  expect (&terminal, "got=hello");
  CHECK (ends (thread, 10000));
  CHECK (ends (start_thread (check_unlocked, &terminal), 60000));
}

TEST (own_terminal, 40,
      "a process can be the terminal of a Windows program that it starts")
{
  for (int pcon = 0; pcon < 2; pcon++)
    {
      CHECK (succeeds (start_child (be_own_terminal, &(bool) { pcon })));
    }
}

static void
wait_until_masked (int pty)
{
  for (double end = now () + 10000; !is_masked (pty); )
    {
      CHECK (now () < end);
      sleep_ms (1);
    }
}

static void
stop_and_read_key (void *unused UNUSED)
{
  CHECK (raise (SIGSTOP) == 0);
  read_key (NULL);
}

FIX (reader_after_fork, 40,
     "a child gets input, although a thread of its parent read before fork()")
{
  open_raw_pty ();
  int pty = pty_number (master), status;
  pthread_t reader = start_thread (read_key, NULL);
  wait_until_masked (pty);
  pid_t pid = start_child (stop_and_read_key, NULL);
  CHECK (waitpid (pid, &status, WUNTRACED) == pid && WIFSTOPPED (status));
  type ("k");
  CHECK (ends (reader, 5000));
  CHECK (!is_masked (pty));
  CHECK (kill (pid, SIGCONT) == 0);
  wait_until_masked (pty);
  type ("k");
  CHECK (succeeds (pid));
}

static void *
poll_slave (void *unused UNUSED)
{
  poll_one (slave, POLLIN, 1000);
  return NULL;
}

static int new_slave;

static void *
read_new_slave (void *unused UNUSED)
{
  char c;
  CHECK (read (new_slave, &c, 1) == 1);
  return NULL;
}

FIX (stale_reader, 40,
     "a reader of a closed slave doesn't disturb those that opened it again")
{
  open_raw_pty ();
  int pty = pty_number (master), old = slave;
  CHECK (!is_masked (pty));
  pthread_t old_reader = start_thread (poll_slave, NULL);
  wait_until_masked (pty);
  CHECK (close (slave) == 0);
  /* Another descriptor, or poll() would go on with the new slave. */
  CHECK (open ("/dev/null", O_RDONLY) == old);
  CHECK ((new_slave = open (ptsname (master), O_RDWR | O_NOCTTY)) >= 0);
  pthread_t new_reader = start_thread (read_new_slave, NULL);
  wait_until_masked (pty);
  CHECK (ends (old_reader, 5000));
  sleep_ms (100);
  CHECK (is_masked (pty));
  type ("k");
  CHECK (ends (new_reader, 5000));
  CHECK (!is_masked (pty));
}

/* ---- Output ---- */

static void
write_in_turns (void)
{
  for (int i = 0; i < 5; i++)
    {
      say ("one\n");
      run_cmd ("echo two");
    }
}

TEST (output_in_order, 40,
      "output of Cygwin and Windows programs doesn't change its order")
{
  for (int pcon = 0; pcon < 2; pcon++)
    {
      start_terminal (&terminal, write_in_turns, pcon);
      for (int i = 0; i < 5; i++)
	{
	  expect (&terminal, "one");
	  expect (&terminal, "two");
	}
      finish (&terminal);
    }
}

static void
type_long_file (void)
{
  FILE *f = fopen ("file", "w");
  CHECK (f);
  for (int i = 0; i < 3000; i++)
    {
      fprintf (f, "line %d.\r\n", i);
    }
  CHECK (fclose (f) == 0);
  run_cmd ("type file");
}

TEST (long_output, 40, "all output of a Windows program arrives")
{
  start_terminal (&terminal, type_long_file, false);
  for (int i = 0; i < 3000; i++)
    {
      char line[100];
      snprintf (line, sizeof line, "line %d.\r", i);
      expect (&terminal, line);
    }
  finish (&terminal);

  /* A pseudo console leaves out what would soon scroll away. */
  start_terminal (&terminal, type_long_file, true);
  expect (&terminal, "line 2999.");
  finish (&terminal);
}

#define WRITE_FOREVER \
  "for /l %i in () do @echo xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"

static void
write_forever (void)
{
  run_cmd (WRITE_FOREVER);
}

RARE (close_during_flood, 40,
     "a terminal can close while a Windows program writes")
{
  for (int pcon = 0; pcon < 2; pcon++)
    {
      start_terminal (&terminal, write_forever, pcon);
      expect (&terminal, "xxx");
      sleep_ms (500);
      CHECK (close (terminal.master) == 0);
      CHECK (ended_by (terminal.program, SIGHUP));
    }
}

static void
kill_while_writing (void)
{
  pid_t pid = start_cmd (WRITE_FOREVER);
  sleep_ms (1000);
  CHECK (kill (pid, SIGTERM) == 0);
  CHECK (ended_by (pid, SIGTERM));
  say ("ended");
}

FIX (kill_during_flood, 40, "a signal ends a Windows program that writes")
{
  talk (kill_while_writing, "xxx", "", "ended", NULL);
}

static void
end_while_writing (void)
{
  pid_t pid = start_cmd (WRITE_FOREVER);
  sleep_ms (1000);
  for (int i = 0; i < 5; i++)
    {
      run_cmd ("echo hello");
    }
  say ("ended");
  CHECK (kill (pid, SIGTERM) == 0);
  CHECK (waitpid (pid, NULL, 0) == pid);
}

FIX (end_during_flood, 40, "a Windows program can end while another one writes")
{
  talk (end_while_writing, "xxx", "", "hello", "", "ended", NULL);
}

static void
end_with_ctrl_c (void)
{
  CHECK (signal (SIGINT, do_nothing) != SIG_ERR);
  run_cmd ("echo ready& %SystemRoot%\\System32\\ping -n 100 127.0.0.1");
  say ("ended");
}

TEST (ctrl_c, 40, "Ctrl+C ends a Windows program")
{
  talk (end_with_ctrl_c, "ready", "", "127.0.0.1", "\003", "ended", NULL);
}

/* With the official DLL, the next test with a pseudo console can fail after
   this one has.  So a RARE one comes next. */
FIX (typed_with_answer, 40,
     "a Windows program gets what is typed when Cygwin asks for the cursor")
{
  start_terminal (&terminal, read_line_in_cmd, true);
  terminal.typed = "hello\r";
  expect (&terminal, "got=hello");
  finish (&terminal);
}

/* ---- Several terminals, and races ---- */

static volatile bool done;

static void *
open_and_close (void *unused UNUSED)
{
  while (!done)
    {
      int m, s;
      /* This can fail on a busy machine, as Cygwin only waits for 500 ms. */
      if (openpty (&m, &s, NULL, NULL, NULL) == 0)
	{
	  CHECK (close (s) == 0);
	  CHECK (close (m) == 0);
	}
      sleep_ms (1);	/* Others need the descriptor table, too. */
    }
  return NULL;
}

static void
read_many_lines (void)
{
  run_cmd ("for /l %i in (1,1,15) do @(" READ_LINE
	   "& for /l %j in (1,1,30) do @echo line)");
}

RARE (several_terminals, 60, "Windows programs run in several ptys at once")
{
  static struct terminal terminals[3];
  for (int pcon = 0; pcon < 2; pcon++)
    {
      done = false;
      pthread_t thread = start_thread (open_and_close, NULL);
      for (int i = 0; i < 3; i++)
	{
	  start_terminal (&terminals[i], read_many_lines, pcon);
	  expect (&terminals[i], "ready");
	}
      for (int line = 0; line < 15; line++)
	{
	  for (int i = 0; i < 3; i++)
	    {
	      write_keys (&terminals[i], "hello\r");
	    }
	  for (int i = 0; i < 3; i++)
	    {
	      expect (&terminals[i], line < 14 ? "ready" : "got=hello");
	    }
	}
      done = true;
      CHECK (ends (thread, 10000));
      for (int i = 0; i < 3; i++)
	{
	  finish (&terminals[i]);
	}
    }
}

static void
run_many (void)
{
  for (int i = 0; i < 40; i++)
    {
      run_cmd ("echo hello");
    }
  say ("ended");
}

static void
return_at_once (void *unused UNUSED)
{
}

static void *
keep_starting (void *unused UNUSED)
{
  while (!done)
    {
      CHECK (succeeds (start_child (return_at_once, NULL)));
      CHECK (succeeds (spawnl (_P_NOWAIT, "/bin/true", "true", NULL)));
    }
  return NULL;
}

/* A thread of the terminal sometimes uses the console of a Windows program.  A
   new process must not inherit it, because it could disappear just then. */
RARE (fork_in_terminal, 60,
      "a terminal can start processes while Windows programs end in it")
{
  for (int pcon = 0; pcon < 2; pcon++)
    {
      start_terminal (&terminal, run_many, pcon);
      done = false;
      pthread_t thread = start_thread (keep_starting, NULL);
      expect (&terminal, "ended");
      done = true;
      CHECK (ends (thread, 10000));
      finish (&terminal);
    }
}

static void *
keep_reading (void *unused UNUSED)
{
  while (!done)
    {
      char keys[100];
      (void) !read (0, keys, sizeof keys);
      sleep_ms (1);	/* Meanwhile, the Windows program gets the input. */
    }
  return NULL;
}

static void
start_while_reading (void)
{
  struct termios cooked;
  CHECK (tcgetattr (0, &cooked) == 0);
  make_raw ();
  pid_t pid = start_cmd ("echo ready& for /l %i in () do @set /p x=");
  CHECK (readable (0, 20000));
  CHECK (fcntl (0, F_SETFL, O_RDWR | O_NONBLOCK) == 0);
  pthread_t thread = start_thread (keep_reading, NULL);
  for (int i = 0; i < 50; i++)
    {
      CHECK (spawnl (_P_WAIT, "/bin/true", "true", NULL) == 0);
    }
  done = true;
  CHECK (ends (thread, 10000));
  CHECK (tcsetattr (0, TCSANOW, &cooked) == 0);
  CHECK (kill (pid, SIGTERM) == 0);
  CHECK (waitpid (pid, NULL, 0) == pid);
  say ("ended");
}

static void *
keep_typing (void *unused UNUSED)
{
  while (!done)
    {
      write_keys (&terminal, "x\r");
      sleep_ms (1);
    }
  return NULL;
}

/* Whoever moves input from a Windows program to a Cygwin program or back needs
   two locks.  A program that is just starting does that, too. */
RARE (start_while_moving_input, 60,
      "a program can start others while it takes input from a Windows program")
{
  for (int pcon = 0; pcon < 2; pcon++)
    {
      done = false;
      start_terminal (&terminal, start_while_reading, pcon);
      expect (&terminal, "ready");
      pthread_t thread = start_thread (keep_typing, NULL);
      expect (&terminal, "ended");
      done = true;
      CHECK (ends (thread, 10000));
      finish (&terminal);
    }
}

/* Let the standard output be another open file of the terminal, or closed. */
static void *
reopen_terminal (void *unused UNUSED)
{
  char name[100];
  CHECK (ttyname_r (0, name, sizeof name) == 0);
  while (!done)
    {
      int fd = open (name, O_RDWR | O_NOCTTY);
      CHECK (fd >= 0);
      CHECK (dup2 (fd, 1) == 1);
      CHECK (close (fd) == 0);
      CHECK (close (1) == 0);
      CHECK (dup2 (0, 1) == 1);
    }
  return NULL;
}

static void
start_while_reopening (void)
{
  pthread_t thread = start_thread (reopen_terminal, NULL);
  /* With a pseudo console, this takes half a second each time. */
  int count = terminal.pcon ? 5 : 100;
  double end = now () + 10000;
  for (int i = 0; i < count && now () < end; i++)
    {
      int status = spawnl (_P_WAIT, getenv ("COMSPEC"), "cmd.exe", "/c",
			   "exit 7", NULL);
      CHECK (WIFEXITED (status) && WEXITSTATUS (status) == 7);
      CHECK (write (2, ".", 1) == 1);	/* for expect(), which is impatient */
    }
  done = true;
  CHECK (ends (thread, 10000));
  say ("ended");
}

RARE (start_while_closing, 60,
      "a Windows program starts while a thread closes the terminal")
{
  for (int pcon = 0; pcon < 2; pcon++)
    {
      start_terminal (&terminal, start_while_reopening, pcon);
      expect (&terminal, "ended");
      finish (&terminal);
    }
}

#endif
