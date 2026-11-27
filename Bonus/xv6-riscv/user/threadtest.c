#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/riscv.h"
#include "user/user.h"

volatile int shared_value = 0;

char stack[PGSIZE] __attribute__((aligned(PGSIZE)));

void
worker(void *arg)
{
  int value = *(int *)arg;

  printf("Worker thread started. TID: %d\n", getpid());

  shared_value = value;

  printf("Worker changed shared_value to %d\n", shared_value);

  thread_exit();
}

int
main(int argc, char *argv[])
{
  int value = 42;
  int tid;
  int joined;

  printf("Main thread PID: %d\n", getpid());
  printf("Initial shared_value: %d\n", shared_value);

  tid = clone(worker, &value, stack);

  if (tid < 0) {
    printf("FAIL: clone failed\n");
    exit(1);
  }

  printf("Created thread: %d\n", tid);

  joined = join();

  if (joined != tid) {
    printf("FAIL: join failed\n");
    exit(1);
  }

  printf("Joined thread: %d\n", joined);
  printf("Final shared_value: %d\n", shared_value);

  if (shared_value == 42) {
    printf("PASS: Threads share memory!\n");
  } else {
    printf("FAIL: Shared memory test failed\n");
    exit(1);
  }

  exit(0);
}