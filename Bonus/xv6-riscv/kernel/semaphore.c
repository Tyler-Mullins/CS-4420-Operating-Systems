
#include "types.h"
#include "riscv.h"
#include "spinlock.h"
#include "defs.h"

// Maximum number of semaphores supported.
#define NSEMS 16

struct semaphore {
  int used;   // Is this semaphore allocated?
  int value;  // Number of available resources.
};

static struct semaphore semaphores[NSEMS];
static struct spinlock sem_lock;

// Initialize the semaphore table.
void
seminit(void)
{
  initlock(&sem_lock, "semaphore");

  for (int i = 0; i < NSEMS; i++) {
    semaphores[i].used = 0;
    semaphores[i].value = 0;
  }
}


// Create a semaphore and return its ID.
int
ksem_create(int initial_value)
{
  if (initial_value < 0)
    return -1;

  acquire(&sem_lock);

  for (int i = 0; i < NSEMS; i++) {
    if (!semaphores[i].used) {
      semaphores[i].used = 1;
      semaphores[i].value = initial_value;

      release(&sem_lock);
      return i;
    }
  }

  release(&sem_lock);
  return -1;
}

// Wait for a semaphore.
int
ksem_wait(int id)
{
  if (id < 0 || id >= NSEMS)
    return -1;

  acquire(&sem_lock);

  if (!semaphores[id].used) {
    release(&sem_lock);
    return -1;
  }

  while (semaphores[id].value == 0) {
    // Register this process as waiting.
    sleep_prepare(&semaphores[id]);

    // Release the semaphore lock before sleeping.
    release(&sem_lock);

    // Sleep until another process signals the semaphore.
    sleep();

    // Check the semaphore again after waking.
    acquire(&sem_lock);

    if (!semaphores[id].used) {
      release(&sem_lock);
      return -1;
    }
  }

  // A resource is available. Claim it.
  semaphores[id].value--;

  release(&sem_lock);
  return 0;
}

// Signal a semaphore.
int
ksem_signal(int id)
{
  if (id < 0 || id >= NSEMS)
    return -1;

  acquire(&sem_lock);

  if (!semaphores[id].used) {
    release(&sem_lock);
    return -1;
  }

  semaphores[id].value++;

  // Wake processes waiting on this semaphore.
  wakeup(&semaphores[id]);

  release(&sem_lock);
  return 0;
}
