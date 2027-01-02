/* shmat() ignores the address that it is given. */
#include "server.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server (NULL);
  int id = shmget (IPC_PRIVATE, 65536, IPC_CREAT | 0600);
  /* an address that is certainly free: attach, detach, attach there again */
  char *free_addr = mmap (NULL, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  munmap (free_addr, 1 << 20);
  free_addr = (char *) (((unsigned long) free_addr + 0xffff) & ~0xffffUL);
  errno = 0;
  char *p = shmat (id, free_addr, 0);
  printf ("%s: shmat (id, %p, 0) = %p, errno %d; expected %p\n", p == free_addr ? "ok" : "BUG", free_addr, p, errno, free_addr);
  if (p != (void *) -1) shmdt (p);
  p = shmat (id, free_addr + 5, SHM_RND);
  printf ("%s: shmat (id, %p, SHM_RND) = %p, errno %d; expected %p\n", p == free_addr ? "ok" : "BUG", free_addr + 5, p, errno, free_addr);
  if (p != (void *) -1) shmdt (p);
  /* an address that is in use must fail with EINVAL */
  char *used = mmap (NULL, 65536, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  errno = 0;
  p = shmat (id, used, 0);
  printf ("%s: shmat (id, %p, 0), where something is mapped = %p, errno %d; expected -1, %d\n", p == (void *) -1 && errno == EINVAL ? "ok" : "BUG", used, p, errno, EINVAL);
  shmctl (id, IPC_RMID, 0);
  stop_server ();
  return 0;
}
