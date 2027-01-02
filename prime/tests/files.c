/* files.c: pread(), pwrite(), posix_fallocate(), asynchronous I/O, and very
   long reads and writes */

#include "test.h"
#include <aio.h>
#include <sys/mman.h>
#include <sys/socket.h>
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

static void
wait_for (const struct aiocb *aio)
{
  while (aio_error (aio) == EINPROGRESS)
    {
      sleep_ms (1);
    }
}

FIX (aio_length, 20, "aio_read() doesn't change aio_nbytes")
{
  char buffer[10];
  int fds[2];
  CHECK (pipe (fds) == 0);
  struct aiocb aio = { .aio_fildes = fds[0], .aio_buf = buffer,
		       .aio_nbytes = sizeof buffer };
  aio.aio_sigevent.sigev_notify = SIGEV_NONE;
  for (int length = 2; length <= 8; length += 2)
    {
      CHECK (write (fds[1], "abcdefgh", length) == length);
      CHECK (aio_read (&aio) == 0);
      wait_for (&aio);
      CHECK (aio_error (&aio) == 0 && aio_return (&aio) == length);
      CHECK (aio.aio_nbytes == sizeof buffer);
    }
}

static struct aiocb *finished;

/* Use the memory of the struct aiocb for something else. */
static void
reuse (int signal UNUSED)
{
  while (aio_error (finished) == EINPROGRESS)
    {
    }
  CHECK (aio_return (finished) == 1);
  memset (finished, 0x55, sizeof *finished);
  signals++;
}

FIX (aio_reused, 20, "a struct aiocb isn't used after the end of aio_read()")
{
  char c;
  int fd = create ("file");
  CHECK (write (fd, "x", 1) == 1);
  handle_signal (SIGUSR1, reuse, SA_RESTART);
  for (int i = 0; i < 300; i++)
    {
      struct aiocb aio = { .aio_fildes = fd, .aio_buf = &c, .aio_nbytes = 1 };
      aio.aio_sigevent.sigev_notify = SIGEV_SIGNAL;
      aio.aio_sigevent.sigev_signo = SIGUSR1;
      finished = &aio;
      CHECK (aio_read (&aio) == 0);
      while (signals <= i)
	{
	  sched_yield ();
	}
    }
}

FIX (aio_bad_list, 20, "lio_listio() notifies, also if a part of it fails")
{
  char c;
  int fd = create ("file");
  CHECK (write (fd, "x", 1) == 1);
  struct aiocb
    good = { .aio_fildes = fd, .aio_buf = &c, .aio_nbytes = 1,
	     .aio_lio_opcode = LIO_READ },
    bad = { .aio_fildes = 1000, .aio_buf = &c, .aio_nbytes = 1,
	    .aio_lio_opcode = LIO_READ },
    nothing = { .aio_lio_opcode = LIO_NOP };
  good.aio_sigevent.sigev_notify = SIGEV_NONE;
  bad.aio_sigevent.sigev_notify = SIGEV_NONE;
  struct sigevent event = { .sigev_notify = SIGEV_SIGNAL,
			    .sigev_signo = SIGUSR1 };
  struct aiocb *list[] = { &bad, &good, &nothing };
  handle_signal (SIGUSR1, count_signal, SA_RESTART);
  for (int first = 0; first < 3; first += 2)
    {
      /* It may fail if it knows already that a part of it does. */
      signals = 0;
      lio_listio (LIO_NOWAIT, list + first, 3 - first, &event);
      while (signals == 0)
	{
	  sleep_ms (1);
	}
      sleep_ms (50);
      CHECK (signals == 1);
    }
  CHECK (aio_error (&bad) == EBADF);
  CHECK (aio_error (&good) == 0 && aio_return (&good) == 1);
}

/* On Cygwin, each struct aiocb pointed to memory of its last list, which was
   free after that, and aio_read() changed a counter in it. */
FIX (aio_after_list, 20, "aio_read() can use what was in a list before")
{
  enum { BLOCKS = 100 };
  char c[2];
  int fd = create ("file"), *blocks[BLOCKS];
  CHECK (write (fd, "x", 1) == 1);
  struct aiocb aios[2];
  for (int i = 0; i < 2; i++)
    {
      aios[i] = (struct aiocb) { .aio_fildes = fd, .aio_buf = &c[i],
				 .aio_nbytes = 1, .aio_lio_opcode = LIO_READ };
      aios[i].aio_sigevent.sigev_notify = SIGEV_NONE;
    }
  struct sigevent event = { .sigev_notify = SIGEV_SIGNAL,
			    .sigev_signo = SIGUSR1 };
  struct aiocb *list[] = { &aios[0], &aios[1] };
  handle_signal (SIGUSR1, count_signal, SA_RESTART);
  CHECK (lio_listio (LIO_NOWAIT, list, 2, &event) == 0);
  while (signals == 0)
    {
      sleep_ms (1);
    }
  sleep_ms (50);
  for (int i = 0; i < BLOCKS; i++)
    {
      CHECK (blocks[i] = calloc (4, sizeof **blocks));
      blocks[i][0] = 1000;
    }
  for (int i = 0; i < 2; i++)
    {
      CHECK (aio_return (&aios[i]) == 1 && aio_read (&aios[i]) == 0);
      wait_for (&aios[i]);
    }
  sleep_ms (50);
  for (int i = 0; i < BLOCKS; i++)
    {
      CHECK (blocks[i][0] == 1000);
    }
}

/* Cygwin takes no longer list. */
enum { READS = 32, BLOCK = 4096 };

static struct aiocb reads[READS];
static char blocks[READS][BLOCK];
static int finished_reads;

static void
finish_read (union sigval number)
{
  int i = number.sival_int;
  CHECK (aio_error (&reads[i]) == 0 && aio_return (&reads[i]) == BLOCK);
  CHECK (blocks[i][0] == i + 1 && blocks[i][BLOCK - 1] == i + 1);
  blocks[i][0] = blocks[i][BLOCK - 1] = 0;
  __atomic_add_fetch (&finished_reads, 1, __ATOMIC_RELEASE);
}

FIX (aio_many, 30, "each of many reads at once notifies once, with its data")
{
  struct aiocb *list[READS];
  int fd = create ("file");
  for (int i = 0; i < READS; i++)
    {
      memset (blocks[i], i + 1, BLOCK);
    }
  CHECK (write (fd, blocks, sizeof blocks) == sizeof blocks);
  memset (blocks, 0, sizeof blocks);
  for (int round = 1; round <= 20; round++)
    {
      for (int i = 0; i < READS; i++)
	{
	  list[i] = &reads[i];
	  reads[i] = (struct aiocb) { .aio_fildes = fd, .aio_buf = blocks[i],
				      .aio_nbytes = BLOCK,
				      .aio_offset = i * BLOCK,
				      .aio_lio_opcode = LIO_READ };
	  reads[i].aio_sigevent.sigev_notify = SIGEV_THREAD;
	  /* Otherwise, Cygwin doesn't notify. */
	  reads[i].aio_sigevent.sigev_signo = SIGUSR1;
	  reads[i].aio_sigevent.sigev_notify_function = finish_read;
	  reads[i].aio_sigevent.sigev_value.sival_int = i;
	}
      CHECK (lio_listio (LIO_NOWAIT, list, READS, NULL) == 0);
      while (__atomic_load_n (&finished_reads, __ATOMIC_ACQUIRE)
	     < round * READS)
	{
	  sleep_ms (1);
	}
    }
  sleep_ms (200);
  CHECK (finished_reads == 20 * READS);
}

FIX (aio_waits, 20, "aio_read() is in progress until the pipe has data")
{
  char buffer[10] = "";
  int fds[2];
  CHECK (pipe (fds) == 0);
  struct aiocb aio = { .aio_fildes = fds[0], .aio_buf = buffer,
		       .aio_nbytes = sizeof buffer };
  aio.aio_sigevent.sigev_notify = SIGEV_NONE;
  CHECK (aio_read (&aio) == 0);
  sleep_ms (200);
  CHECK (aio_error (&aio) == EINPROGRESS);
  CHECK (write (fds[1], "abc", 3) == 3);
  wait_for (&aio);
  CHECK (aio_error (&aio) == 0 && aio_return (&aio) == 3);
  CHECK (strcmp (buffer, "abc") == 0);
}

FIX (aio_failures, 20, "reads that fail don't keep others from working")
{
  char c = 0;
  int fd = create ("file"), only_writes = open ("file", O_WRONLY);
  CHECK (write (fd, "x", 1) == 1);
  for (int i = 0; i < 20; i++)
    {
      struct aiocb bad = { .aio_fildes = only_writes, .aio_buf = &c,
			   .aio_nbytes = 1 };
      bad.aio_sigevent.sigev_notify = SIGEV_NONE;
      /* Cygwin notices it here already, but Linux doesn't. */
      aio_read (&bad);
      wait_for (&bad);
      CHECK (aio_error (&bad) == EBADF && aio_return (&bad) == -1);
    }
  struct aiocb good = { .aio_fildes = fd, .aio_buf = &c, .aio_nbytes = 1 };
  good.aio_sigevent.sigev_notify = SIGEV_NONE;
  CHECK (aio_read (&good) == 0);
  wait_for (&good);
  CHECK (aio_error (&good) == 0 && aio_return (&good) == 1 && c == 'x');
}

FIX (aio_end, 20, "aio_read() at the end of a file returns 0")
{
  char c;
  int fd = create ("file");
  for (off_t length = 0; length < 2; length++)
    {
      for (off_t offset = length; offset < 10000; offset += 5000)
	{
	  struct aiocb aio = { .aio_fildes = fd, .aio_buf = &c,
			       .aio_nbytes = 1, .aio_offset = offset };
	  aio.aio_sigevent.sigev_notify = SIGEV_NONE;
	  CHECK (aio_read (&aio) == 0);
	  wait_for (&aio);
	  CHECK (aio_error (&aio) == 0 && aio_return (&aio) == 0);
	}
      CHECK (write (fd, "x", 1) == 1);
    }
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
  wait_for (&aio);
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

#ifdef __CYGWIN__
  fd = open ("/dev/null", O_WRONLY | O_TEXT);
  CHECK (write (fd, memory, size) == 0x7ffff000);
#endif

  CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, fds) == 0);
  CHECK (write (fds[0], "abcde", 5) == 5);
  CHECK (readv (fds[1], &(struct iovec) { memory, size - 2 }, 1) == 5);
  CHECK (memcmp (memory, "abcde", 5) == 0);
}
