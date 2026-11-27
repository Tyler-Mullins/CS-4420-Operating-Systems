
#include "kernel/types.h"
#include "user/user.h"

#define NUM_CHILDREN 3
#define WORK 30000000

int
main(void)
{
  for (int i = 0; i < NUM_CHILDREN; i++) {
    int pid = fork();

    if (pid < 0) {
      printf("fork failed\n");
      exit(1);
    }

    if (pid == 0) {
      printf("Child %d (PID %d): START\n", i, getpid());

      // CPU-bound work: do not sleep or yield.
      volatile int result = 0;
      for (int j = 0; j < WORK; j++) {
        result += j;
      }

      printf("Child %d (PID %d): FINISHED\n", i, getpid());
      exit(0);
    }
  }

  // Wait for all children to finish.
  for (int i = 0; i < NUM_CHILDREN; i++) {
    wait(0);
  }

  printf("All children finished.\n");
  exit(0);
}
