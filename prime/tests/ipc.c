/* ipc.c: POSIX semaphores with names, shared memory and message queues */

#include "test.h"
#include <mqueue.h>
#include <semaphore.h>
#include <sys/mman.h>

/* The name of each object, and the file that it is */
#define NAME "/prime-test"
#define SHM_FILE "/dev/shm/prime-test"
#define SEM_FILE "/dev/shm/sem.prime-test"

/*** Message queues ***/

FIX (queue_access, 20, "a queue opened for reading can't send, and vice versa")
{
  struct mq_attr attributes = { .mq_maxmsg = 2, .mq_msgsize = 10 };
  struct timespec past = { 0 };
  char data[10];
  mq_unlink (NAME);
  mqd_t both = mq_open (NAME, O_RDWR | O_CREAT | O_EXCL, 0600, &attributes);
  mqd_t reader = mq_open (NAME, O_RDONLY | O_NONBLOCK);
  mqd_t writer = mq_open (NAME, O_WRONLY);
  CHECK (both != (mqd_t) -1 && reader != (mqd_t) -1 && writer != (mqd_t) -1);
  CHECK (mq_unlink (NAME) == 0);

  CHECK (mq_send (reader, "x", 1, 0) == -1 && errno == EBADF);
  CHECK (mq_receive (reader, data, sizeof data, NULL) == -1 && errno == EAGAIN);
  CHECK (mq_send (writer, "abc", 3, 0) == 0);
  CHECK (mq_receive (writer, data, sizeof data, NULL) == -1 && errno == EBADF);
  CHECK (mq_timedreceive (writer, data, sizeof data, NULL, &past) == -1
	 && errno == EBADF);
  CHECK (mq_receive (reader, data, sizeof data, NULL) == 3);
  CHECK (mq_send (both, "de", 2, 0) == 0);
  CHECK (mq_receive (both, data, sizeof data, NULL) == 2);
}
