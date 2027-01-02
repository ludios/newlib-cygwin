/* dsp.c: test /dev/dsp, the sound card

   They play silence. */

#include "test.h"

#ifdef __CYGWIN__
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/soundcard.h>

/* How many bytes /dev/dsp plays or records per second, unless told otherwise */
#define RATE 8000

/* 30 s, which is much more than fits into the buffers: they hold 1.5 s. */
static char sound[30 * RATE];

/* Open the sound card, and end the test if there is none. */
static int
open_dsp (int flags)
{
  if (waveOutGetNumDevs () == 0 || waveInGetNumDevs () == 0)
    {
      SKIP ("no sound card");
    }
  int fd = open ("/dev/dsp", flags);
  CHECK (fd >= 0);
  memset (sound, 0x80, sizeof sound);
  return fd;
}

FIX (no_sound_card, 5, "open() fails if there is no sound card")
{
  if (waveOutGetNumDevs () > 0)
    {
      SKIP ("there is a sound card");
    }
  CHECK (open ("/dev/dsp", O_WRONLY) == -1 && errno == ENXIO);
  CHECK (open ("/dev/dsp", O_RDWR) == -1 && errno == ENXIO);
}

TEST (play, 30, "SNDCTL_DSP_SYNC waits until everything was played")
{
  audio_buf_info before, during, after;
  int fd = open_dsp (O_WRONLY);
  CHECK (ioctl (fd, SNDCTL_DSP_GETOSPACE, &before) == 0);
  double begin = now ();
  CHECK (write (fd, sound, RATE) == RATE);
  CHECK (ioctl (fd, SNDCTL_DSP_GETOSPACE, &during) == 0);
  CHECK (during.bytes < before.bytes);
  CHECK (ioctl (fd, SNDCTL_DSP_SYNC, NULL) == 0);
  CHECK (now () - begin > 900);
  CHECK (ioctl (fd, SNDCTL_DSP_GETOSPACE, &after) == 0);
  CHECK (after.bytes == before.bytes);
}

TEST (close_plays, 30, "close() waits until everything was played")
{
  int fd = open_dsp (O_WRONLY);
  double begin = now ();
  CHECK (write (fd, sound, RATE / 2) == RATE / 2);
  CHECK (close (fd) == 0);
  CHECK (now () - begin > 400);
}

TEST (format, 30, "a program can choose the format")
{
  int format = AFMT_S16_LE, channels = 2, rate = 44100;
  int fd = open_dsp (O_WRONLY);
  CHECK (ioctl (fd, SNDCTL_DSP_SETFMT, &format) == 0 && format == AFMT_S16_LE);
  CHECK (ioctl (fd, SNDCTL_DSP_CHANNELS, &channels) == 0 && channels == 2);
  CHECK (ioctl (fd, SNDCTL_DSP_SPEED, &rate) == 0 && rate == 44100);
  /* Now, this is half of a second, and not 10 s. */
  memset (sound, 0, sizeof sound);
  double begin = now ();
  CHECK (write (fd, sound, 10 * RATE) == 10 * RATE);
  CHECK (close (fd) == 0);
  double took = now () - begin;
  CHECK (took > 350 && took < 8000);
}

TEST (record, 30, "a program can record sound")
{
  int fd = open_dsp (O_RDONLY);
  double begin = now ();
  CHECK (read (fd, sound, RATE / 2) == RATE / 2);
  CHECK (now () - begin > 400);
  CHECK (readable (fd, -1));
}

TEST (nonblocking, 30, "O_NONBLOCK works, and poll() tells when to go on")
{
  /* Two blocks of 16 KB, which take 2 s each */
  int blocks = 2 << 16 | 14, size, sum = 0;
  int fd = open_dsp (O_WRONLY | O_NONBLOCK);
  CHECK (ioctl (fd, SNDCTL_DSP_SETFRAGMENT, &blocks) == 0);
  CHECK (writable (fd, 0));
  while ((size = write (fd, sound, RATE / 8)) > 0)
    {
      sum += size;
    }
  CHECK (size == -1 && errno == EAGAIN);
  CHECK (sum >= 32768 && sum < (int) sizeof sound);
  CHECK (!writable (fd, 0));
  CHECK (writable (fd, -1));
  CHECK (write (fd, sound, RATE / 8) > 0);
  CHECK (ioctl (fd, SNDCTL_DSP_RESET, NULL) == 0);
  CHECK (writable (fd, 0));
}

/* Check that a thread can use the sound card, i.e. that no other one owns the
   lock of the DLL. */
static void *
use_dsp (void *fd)
{
  audio_buf_info info;
  CHECK (ioctl (*(int *) fd, SNDCTL_DSP_RESET, NULL) == 0);
  CHECK (ioctl (*(int *) fd, SNDCTL_DSP_GETOSPACE, &info) == 0);
  CHECK (write (*(int *) fd, sound, 100) == 100);
  CHECK (ioctl (*(int *) fd, SNDCTL_DSP_RESET, NULL) == 0);
  return NULL;
}

FIX (long_write, 30, "write() can get more than 4 GB, and takes what fits")
{
  const size_t sizes[] = { INT_MAX, 3ULL << 30, (4ULL << 30) + 4 };
  audio_buf_info info;
  /* A sparse file needs no memory. */
  int file = open ("sound", O_RDWR | O_CREAT, 0600);
  CHECK (ftruncate (file, sizes[2]) == 0);
  void *long_sound = mmap (NULL, sizes[2], PROT_READ, MAP_SHARED, file, 0);
  CHECK (long_sound != MAP_FAILED);
  for (int i = 0; i < 3; i++)
    {
      int fd = open_dsp (O_WRONLY | O_NONBLOCK);
      CHECK (write (fd, long_sound, 4) == 4);
      ssize_t written = write (fd, long_sound, sizes[i]);
      CHECK (ioctl (fd, SNDCTL_DSP_GETOSPACE, &info) == 0);
      CHECK (written > 4 && written <= info.fragstotal * info.fragsize);
      CHECK (ioctl (fd, SNDCTL_DSP_RESET, NULL) == 0 && close (fd) == 0);
    }
}

FIX (invalid_pointers, 30, "invalid pointers don't crash the program")
{
  int fd = open_dsp (O_RDWR);
  CHECK (write (fd, invalid, 100) == -1 && errno == EFAULT);
  CHECK (read (fd, invalid, 100) == -1 && errno == EFAULT);
  CHECK (ioctl (fd, SNDCTL_DSP_SETFMT, invalid) == -1 && errno == EFAULT);
  CHECK (ioctl (fd, SNDCTL_DSP_GETOSPACE, invalid) == -1 && errno == EFAULT);
  CHECK (ends (start_thread (use_dsp, &fd), 10000));
}

static int fd_of_handler;

static void
close_fd (int signal UNUSED)
{
  CHECK (close (fd_of_handler) == 0);
}

/* Send a signal to this process in 300 ms. */
static void
send_signal (void (*handler) (int))
{
  set_alarm (handler, SA_RESTART, 300, 0);
}

TEST (jump_out_of_write, 30, "a signal handler can leave write() by longjmp()")
{
  int fd = open_dsp (O_WRONLY);
  if (sigsetjmp (jump_target, 1) == 0)
    {
      send_signal (jump);
      (void) !write (fd, sound, sizeof sound);
      CHECK (!"write() returned");
    }
  CHECK (ends (start_thread (use_dsp, &fd), 10000));
}

static void
do_nothing (int signal UNUSED)
{
}

FIX (signal_during_write, 30, "a signal ends write(), unless it has SA_RESTART")
{
  int fd = open_dsp (O_WRONLY);
  send_signal (do_nothing);
  CHECK (siginterrupt (SIGALRM, 0) == 0);
  CHECK (write (fd, sound, 3 * RATE) == 3 * RATE);
  CHECK (ioctl (fd, SNDCTL_DSP_RESET, NULL) == 0);
  send_signal (do_nothing);
  CHECK (siginterrupt (SIGALRM, 1) == 0);
  ssize_t size = write (fd, sound, sizeof sound);
  CHECK (size > 0 && size < (ssize_t) sizeof sound);
  CHECK (ends (start_thread (use_dsp, &fd), 10000));
}

FIX (close_in_handler, 30,
     "a signal handler can close the sound card during write()")
{
  fd_of_handler = open_dsp (O_WRONLY);
  send_signal (close_fd);
  CHECK (write (fd_of_handler, sound, sizeof sound) < (ssize_t) sizeof sound);
  int fd = open_dsp (O_WRONLY);
  CHECK (ends (start_thread (use_dsp, &fd), 10000));
}

/* How much a thread has played or recorded */
static ssize_t done;

static void *
play_all (void *fd)
{
  done = write (*(int *) fd, sound, sizeof sound);
  return NULL;
}

static void *
record_all (void *fd)
{
  done = read (*(int *) fd, sound, sizeof sound);
  return NULL;
}

static void *
play_and_sync (void *fd)
{
  /* 1.25 s */
  done = write (*(int *) fd, sound, RATE * 5 / 4);
  ioctl (*(int *) fd, SNDCTL_DSP_SYNC, NULL);
  return NULL;
}

/* Close or reset the sound card while a thread is in use(), and check that this
   ends early. */
static void
interrupt (int flags, void *(*use) (void *), bool reset)
{
  int fd = open_dsp (flags);
  pthread_t thread = start_thread (use, &fd);
  CHECK (!ends (thread, 500));
  CHECK ((reset ? ioctl (fd, SNDCTL_DSP_RESET, NULL) : close (fd)) == 0);
  CHECK (ends (thread, 10000));
  CHECK (done < (ssize_t) sizeof sound);
}

FIX (close_during_write, 30, "write() ends if another thread closes the card")
{
  interrupt (O_WRONLY, play_all, false);
}

RARE (reset_during_write, 30, "write() ends if another thread resets the card")
{
  interrupt (O_WRONLY, play_all, true);
}

FIX (close_during_read, 30, "read() ends if another thread closes the card")
{
  interrupt (O_RDONLY, record_all, false);
}

RARE (reset_during_read, 30, "read() ends if another thread resets the card")
{
  interrupt (O_RDONLY, record_all, true);
}

RARE (close_during_sync, 30, "SYNC ends if another thread closes the card")
{
  interrupt (O_WRONLY, play_and_sync, false);
}

FIX (reset_during_sync, 30, "SYNC ends if another thread resets the card")
{
  interrupt (O_WRONLY, play_and_sync, true);
}

static void *
poll_until_closed (void *fd)
{
  CHECK (poll_one (*(int *) fd, POLLIN, -1) == POLLNVAL);
  return NULL;
}

FIX (close_during_poll, 30, "poll() ends if another thread closes the card")
{
  /* Two blocks of 128 KB, which take 16 s each */
  int blocks = 2 << 16 | 17;
  int fd = open_dsp (O_RDONLY | O_NONBLOCK);
  CHECK (ioctl (fd, SNDCTL_DSP_SETFRAGMENT, &blocks) == 0);
  /* Only read() starts to record. */
  CHECK (read (fd, sound, 1) == -1 && errno == EAGAIN);
  pthread_t thread = start_thread (poll_until_closed, &fd);
  CHECK (!ends (thread, 300));
  CHECK (close (fd) == 0);
  CHECK (ends (thread, 10000));
}

TEST (cancel_write, 30, "pthread_cancel() ends write()")
{
  int fd = open_dsp (O_WRONLY);
  pthread_t thread = start_thread (play_all, &fd);
  CHECK (!ends (thread, 300));
  CHECK (pthread_cancel (thread) == 0);
  CHECK (ends (thread, 10000));
  CHECK (ends (start_thread (use_dsp, &fd), 10000));
}

static void
just_exit (void *unused UNUSED)
{
}

static void
run_true (void *unused UNUSED)
{
  execl ("/bin/true", "true", NULL);
  CHECK (!"execl()");
}

static void
play_sound (void *fd)
{
  CHECK (write (*(int *) fd, sound, RATE / 4) == RATE / 4);
  CHECK (ioctl (*(int *) fd, SNDCTL_DSP_SYNC, NULL) == 0);
  CHECK (close (*(int *) fd) == 0);
}

FIX (fork_while_playing, 30, "children of a playing program can exit")
{
  int fd = open_dsp (O_WRONLY);
  CHECK (write (fd, sound, RATE / 2) == RATE / 2);
  CHECK (succeeds (start_child (just_exit, NULL)));
  CHECK (write (fd, sound, RATE / 2) == RATE / 2);
  CHECK (succeeds (start_child (run_true, NULL)));
  CHECK (write (fd, sound, RATE / 2) == RATE / 2);
  CHECK (succeeds (start_child (play_sound, &fd)));
  play_sound (&fd);
}

static void
record_in_child (void *fd)
{
  CHECK (readable (*(int *) fd, -1));
  CHECK (read (*(int *) fd, sound, 100) == 100);
}

TEST (fork_while_recording, 30, "children of a recording program can record")
{
  int fd = open_dsp (O_RDONLY);
  CHECK (read (fd, sound, 100) == 100);
  CHECK (succeeds (start_child (record_in_child, &fd)));
  CHECK (read (fd, sound, 100) == 100);
}

/* Return whether a descriptor is open in a program that is started with
   exec(). */
static bool
survives_exec (int fd)
{
  char path[40];
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      snprintf (path, sizeof path, "/proc/self/fd/%d", fd);
      execl ("/bin/test", "test", "-e", path, NULL);
      _exit (99);
    }
  int status;
  CHECK (waitpid (pid, &status, 0) == pid && WIFEXITED (status));
  CHECK (WEXITSTATUS (status) <= 1);
  return WEXITSTATUS (status) == 0;
}

FIX (close_on_exec, 30, "each descriptor has a flag FD_CLOEXEC of its own")
{
  int fd = open_dsp (O_WRONLY), copy = dup (fd);
  int closed = open ("/dev/dsp", O_WRONLY | O_CLOEXEC);
  CHECK (copy >= 0 && closed >= 0);
  CHECK (fcntl (closed, F_GETFD) == FD_CLOEXEC);
  CHECK (write (fd, sound, 100) == 100);
  CHECK (fcntl (copy, F_SETFD, FD_CLOEXEC) == 0);
  CHECK (fcntl (copy, F_GETFD) == FD_CLOEXEC);
  CHECK (fcntl (fd, F_GETFD) == 0);
  CHECK (survives_exec (fd));
  CHECK (!survives_exec (copy));
  CHECK (!survives_exec (closed));
}

FIX (exec, 30, "a program can play on a descriptor that it was started with")
{
  /* Give the handles of the sound card high numbers, which nothing else has in
     the new program. */
  for (int i = 0; i < 500; i++)
    {
      CHECK (CreateEventA (NULL, TRUE, TRUE, NULL));
    }
  /* The new program only gets the copy, which doesn't have the flag. */
  int fd = open_dsp (O_WRONLY | O_CLOEXEC);
  CHECK (write (fd, sound, RATE / 4) == RATE / 4);
  CHECK (dup2 (fd, 1) == 1);
  CHECK (fcntl (fd, F_SETFD, FD_CLOEXEC) == 0);
  double begin = now ();
  /* Unlike others, dd also checks that close() works. */
  CHECK (system ("dd if=/dev/zero bs=4000 count=1 status=none") == 0);
  CHECK (now () - begin > 400);
}

/* The descriptor that other threads use while one closes and reopens it */
static int reopened;
static volatile bool stop;

static void *
write_reopened (void *unused UNUSED)
{
  while (!stop)
    {
      /* Not much, because close() waits until it was played */
      (void) !write (reopened, sound, 1);
      spin_ms (0.1);
    }
  return NULL;
}

static void *
read_reopened (void *unused UNUSED)
{
  char text[64];
  while (!stop)
    {
      (void) !read (reopened, text, sizeof text);
      poll_one (reopened, POLLIN | POLLOUT, 1);
    }
  return NULL;
}

static void *
change_reopened (void *unused UNUSED)
{
  audio_buf_info info;
  while (!stop)
    {
      int format = AFMT_S16_LE;
      ioctl (reopened, SNDCTL_DSP_GETOSPACE, &info);
      ioctl (reopened, SNDCTL_DSP_GETISPACE, &info);
      ioctl (reopened, SNDCTL_DSP_RESET, NULL);
      ioctl (reopened, SNDCTL_DSP_SETFMT, &format);
      ioctl (reopened, SNDCTL_DSP_SYNC, NULL);
    }
  return NULL;
}

/* Close and reopen the sound card for some seconds, while two other threads
   use it. */
static void
reopen (int flags, void *(*use1) (void *), void *(*use2) (void *))
{
  reopened = open_dsp (flags);
  pthread_t thread1 = start_thread (use1, NULL);
  pthread_t thread2 = start_thread (use2, NULL);
  double end = now () + 2000;
  int n;
  for (n = 0; now () < end; n++)
    {
      spin_ms (n % 4 * 2);
      CHECK (close (reopened) == 0);
      CHECK (open ("/dev/dsp", flags) == reopened);
    }
  stop = true;
  CHECK (ends (thread1, 10000));
  CHECK (ends (thread2, 10000));
}

RARE (reopen_during_read, 30,
      "a thread can close and reopen the card while others record")
{
  reopen (O_RDWR | O_NONBLOCK, read_reopened, read_reopened);
}

RARE (reopen_during_ioctl, 30,
      "a thread can close and reopen the card while others change it")
{
  reopen (O_RDWR | O_NONBLOCK, write_reopened, change_reopened);
}

TEST (no_leaks, 30, "open() and close() don't leak handles")
{
  int fd = open_dsp (O_RDWR), before = 0;
  close (fd);
  for (int i = 0; i < 30; i++)
    {
      fd = open_dsp (O_RDWR);
      CHECK (write (fd, sound, 100) == 100);
      CHECK (ioctl (fd, SNDCTL_DSP_RESET, NULL) == 0);
      CHECK (close (fd) == 0);
      if (i == 9)
	{
	  before = count_handles ();
	}
    }
  CHECK (count_handles () < before + 10);
}
#endif
