/* files.c: pread(), pwrite(), posix_fallocate(), asynchronous I/O, and very
   long reads and writes */

#include "test.h"
#include <aio.h>
#include <sys/mman.h>
#include <sys/uio.h>

#ifndef FALLOC_FL_KEEP_SIZE
/* The Cygwin that the compiler comes with is older than this function. */
#include <dlfcn.h>
#define FALLOC_FL_PUNCH_HOLE 0x0001
#define FALLOC_FL_ZERO_RANGE 0x0002
#define FALLOC_FL_KEEP_SIZE 0x1000

static inline int
fallocate (int fd, int mode, off_t offset, off_t length)
{
  int (*function) (int, int, off_t, off_t) = dlsym (RTLD_DEFAULT, "fallocate");
  CHECK (function);
  return function (fd, mode, offset, length);
}
#endif

static int
create (const char *name)
{
  int fd = open (name, O_RDWR | O_CREAT | O_TRUNC, 0600);
  CHECK (fd >= 0);
  return fd;
}

/*** posix_fallocate() ***/

/* Windows allocates this much at once for a sparse file, which has holes. */
enum { PIECE = 65536 };

static char data[4 * PIECE], copy[4 * PIECE];

/* Create a file that begins with data, and has a hole at the end. */
static void
create_sparse (const char *name)
{
  int fd = create (name);
  memset (data, 'd', sizeof data);
  CHECK (write (fd, data, sizeof data) == sizeof data);
  CHECK (ftruncate (fd, 2 * sizeof data) == 0);
  CHECK (fallocate (fd, FALLOC_FL_PUNCH_HOLE | FALLOC_FL_KEEP_SIZE,
		    sizeof data, sizeof data) == 0);
  CHECK (close (fd) == 0);
}

FIX (allocate_write_only, 20, "posix_fallocate() keeps the data with O_WRONLY")
{
  for (int i = 0; i < 2; i++)
    {
      struct stat s;
      create_sparse ("sparse");
      int fd = open ("sparse", O_RDWR), writer = open ("sparse", O_WRONLY);
      if (i == 0)
	{
	  CHECK (posix_fallocate (writer, 0, 2 * sizeof data) == 0);
	}
      else
	{
	  CHECK (fallocate (writer, FALLOC_FL_KEEP_SIZE, 1, 3 * sizeof data)
		 == 0);
	}
      CHECK (read (fd, copy, sizeof copy) == sizeof copy);
      CHECK (memcmp (data, copy, sizeof data) == 0);
      CHECK (read (fd, copy, sizeof copy) == sizeof copy);
      CHECK (copy[0] == 0 && memcmp (copy, copy + 1, sizeof copy - 1) == 0);
      CHECK (fsync (writer) == 0);
      CHECK (fstat (fd, &s) == 0 && s.st_size == 2 * sizeof data);
      CHECK (s.st_blocks * S_BLKSIZE >= s.st_size);
    }
}

/* FALLOC_FL_ZERO_RANGE has to know where the holes are, too. */
FIX (zero_range, 20, "FALLOC_FL_ZERO_RANGE clears data, but nothing else")
{
  for (int i = 0; i < 2; i++)
    {
      create_sparse ("sparse");
      int fd = open ("sparse", i ? O_WRONLY : O_RDWR);
      CHECK (fallocate (fd, FALLOC_FL_ZERO_RANGE, PIECE - 1, 6 * PIECE) == 0);
      fd = open ("sparse", O_RDONLY);
      CHECK (read (fd, copy, sizeof copy) == sizeof copy);
      CHECK (memcmp (data, copy, PIECE - 1) == 0);
      CHECK (copy[PIECE - 1] == 0
	     && memcmp (copy + PIECE - 1, copy + PIECE, 3 * PIECE) == 0);
    }
}

/* Windows tells where the data is, but only 4096 pieces fit into the buffer.
   This needs 512 MB on the disk for a moment. */
FIX (allocate_many_pieces, 60, "posix_fallocate() keeps data with many holes")
{
  enum { COUNT = 4100 };
  const off_t size = (off_t) COUNT * 2 * PIECE;
  create_sparse ("sparse");
  int fd = open ("sparse", O_RDWR);
  CHECK (unlink ("sparse") == 0);
  CHECK (fallocate (fd, FALLOC_FL_PUNCH_HOLE | FALLOC_FL_KEEP_SIZE,
		    0, sizeof data) == 0);
  CHECK (ftruncate (fd, size) == 0);
  for (off_t i = 0; i < size; i += 2 * PIECE)
    {
      CHECK (pwrite (fd, "data", 4, i) == 4);
    }
  CHECK (posix_fallocate (fd, 0, size) == 0);
  for (off_t i = 0; i < size; i += 2 * PIECE)
    {
      CHECK (pread (fd, copy, 4, i) == 4 && memcmp (copy, "data", 4) == 0);
    }
  CHECK (ftruncate (fd, 0) == 0);
}

/*** pread() and pwrite() ***/

enum { OTHERS = 200 };

/* What this program does if the next test starts it again, with the name of a
   descriptor: check that it's still "right", also after opening other files. */
static void __attribute__ ((constructor))
use_inherited (void)
{
  const char *name = getenv ("INHERITED");
  int others[OTHERS];
  char c[5];
  if (!name)
    return;
  int fd = atoi (name);
  CHECK (pread (fd, c, 5, 0) == 5 && memcmp (c, "right", 5) == 0);
  for (int i = 0; i < OTHERS; i++)
    {
      others[i] = create ("other");
      CHECK (write (others[i], "other", 5) == 5);
    }
  CHECK (pread (fd, c, 5, 0) == 5 && memcmp (c, "right", 5) == 0);
  CHECK (pwrite (fd, "R", 1, 0) == 1);
  CHECK (close (fd) == 0);
  for (int i = 0; i < OTHERS; i++)
    {
      CHECK (pread (others[i], c, 5, 0) == 5 && memcmp (c, "other", 5) == 0);
      CHECK (close (others[i]) == 0);
    }
  exit (0);
}

FIX (pread_after_exec, 20, "a program can pread() a file it gets by exec()")
{
  char number[20], c;
  int fd = create ("right");
  CHECK (write (fd, "right", 5) == 5);
  snprintf (number, sizeof number, "%d", fd);
  CHECK (setenv ("INHERITED", number, 1) == 0);
  pid_t pid = fork ();
  if (pid == 0)
    {
      CHECK (pread (fd, &c, 1, 1) == 1 && c == 'i');
      execl ("/proc/self/exe", "files", NULL);
      _exit (127);
    }
  CHECK (succeeds (pid));
  CHECK (pread (fd, &c, 1, 0) == 1 && c == 'R');
}

/*** Asynchronous I/O ***/

/* Whatever aio_offset is, and in the order of the calls */
FIX (aio_append, 20, "aio_write() appends with O_APPEND")
{
  enum { COUNT = 26 };
  struct aiocb writes[COUNT] = { };
  char text[COUNT + 10] = "";
  CHECK (write (create ("file"), "first,", 6) == 6);
  int fd = open ("file", O_RDWR | O_APPEND);
  handle_signal (SIGUSR1, count_signal, SA_RESTART);
  for (int i = 0; i < COUNT; i++)
    {
      writes[i].aio_fildes = fd;
      writes[i].aio_buf = "abcdefghijklmnopqrstuvwxyz" + i;
      writes[i].aio_nbytes = 1;
      writes[i].aio_offset = i % 3;
      writes[i].aio_sigevent.sigev_notify = SIGEV_NONE;
    }
  writes[COUNT - 1].aio_sigevent.sigev_notify = SIGEV_SIGNAL;
  writes[COUNT - 1].aio_sigevent.sigev_signo = SIGUSR1;
  for (int i = 0; i < COUNT; i++)
    {
      CHECK (aio_write (&writes[i]) == 0);
    }
  for (int i = 0; i < COUNT; i++)
    {
      while (aio_error (&writes[i]) == EINPROGRESS)
	{
	  sleep_ms (1);
	}
      CHECK (aio_error (&writes[i]) == 0 && aio_return (&writes[i]) == 1);
    }
  CHECK (pread (fd, text, sizeof text, 0) == 6 + COUNT);
  CHECK (strcmp (text, "first,abcdefghijklmnopqrstuvwxyz") == 0);
  while (signals == 0)
    {
      sleep_ms (1);
    }
  CHECK (signals == 1);
}

FIX (aio_list, 20, "lio_listio() notifies when all of the list is done")
{
  char data[3];
  int fds[2];
  CHECK (pipe (fds) == 0);
  int fd = open ("file", O_RDWR | O_CREAT | O_APPEND, 0600);
  struct aiocb
    write_now = { .aio_fildes = fd, .aio_buf = "abc", .aio_nbytes = 3,
		  .aio_lio_opcode = LIO_WRITE },
    nothing = { .aio_lio_opcode = LIO_NOP },
    read_later = { .aio_fildes = fds[0], .aio_buf = data, .aio_nbytes = 3,
		   .aio_lio_opcode = LIO_READ };
  write_now.aio_sigevent.sigev_notify = SIGEV_NONE;
  read_later.aio_sigevent.sigev_notify = SIGEV_NONE;
  struct sigevent event = { .sigev_notify = SIGEV_SIGNAL,
			    .sigev_signo = SIGUSR1 };
  struct aiocb *list[] = { &write_now, &nothing, NULL, &read_later };
  handle_signal (SIGUSR1, count_signal, SA_RESTART);

  CHECK (lio_listio (LIO_NOWAIT, list, 3, &event) == 0);
  while (signals == 0)
    {
      sleep_ms (1);
    }

  CHECK (lio_listio (LIO_NOWAIT, list + 1, 3, &event) == 0);
  /* lio_listio() doesn't need it anymore.  SIGUSR2 would end the test. */
  event.sigev_signo = SIGUSR2;
  sleep_ms (200);
  CHECK (signals == 1);
  CHECK (write (fds[1], "abc", 3) == 3);
  while (signals == 1)
    {
      sleep_ms (1);
    }
  CHECK (aio_error (&read_later) == 0 && aio_return (&read_later) == 3);
}

/*** Lengths of 4 GB and more ***/

/* Return the address of that much memory.  It's the same 16 MB again and again,
   because Windows looks whether it can write to all of it. */
static char *
map_repeatedly (size_t size)
{
  const size_t piece = 16 << 20;
  int fd = create ("memory");
  CHECK (ftruncate (fd, piece) == 0);
  size = (size + piece - 1) / piece * piece;
  char *memory = mmap (NULL, size, PROT_NONE,
		       MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
  CHECK (memory != MAP_FAILED && munmap (memory, size) == 0);
  for (size_t i = 0; i < size; i += piece)
    {
      CHECK (mmap (memory + i, piece, PROT_READ | PROT_WRITE,
		   MAP_SHARED | MAP_FIXED, fd, 0) == memory + i);
    }
  CHECK (close (fd) == 0);
  return memory;
}

/* Windows functions have lengths of 32 bits, so they would only see the 2. */
FIX (long_transfers, 60, "a program can pass a buffer of more than 4 GB")
{
  const size_t size = (4ULL << 30) + 2;
  char *memory = map_repeatedly (size);
  int fd = create ("file"), fds[2];
  CHECK (write (fd, "0123456789", 10) == 10 && lseek (fd, 0, SEEK_SET) == 0);
  CHECK (read (fd, memory, size) == 10);
  CHECK (memcmp (memory, "0123456789", 10) == 0);
  CHECK (pread (fd, memory, size, 3) == 7);
  CHECK (memcmp (memory, "3456789789", 10) == 0);
  CHECK (lseek (fd, 1, SEEK_SET) == 1);
  CHECK (readv (fd, &(struct iovec) { memory, size }, 1) == 9);
  struct aiocb aio = { .aio_fildes = fd, .aio_buf = memory, .aio_nbytes = size,
		       .aio_offset = 4 };
  CHECK (aio_read (&aio) == 0);
  while (aio_error (&aio) == EINPROGRESS)
    {
      sleep_ms (1);
    }
  CHECK (aio_error (&aio) == 0 && aio_return (&aio) == 6);

  /* As much as fits into the pipe gets there. */
  CHECK (pipe (fds) == 0);
  set_nonblocking (fds[0], true);
  set_nonblocking (fds[1], true);
  for (size_t i = 0; i < sizeof data; i++)
    {
      data[i] = memory[i] = i % 251;
    }
  ssize_t written = write (fds[1], memory, size);
  CHECK (written > 2 && written <= (ssize_t) sizeof data);
  CHECK (read (fds[0], memory, size) == written);
  CHECK (memcmp (memory, data, written) == 0);
  CHECK (read (fds[0], memory, size) == -1 && errno == EAGAIN);
}
