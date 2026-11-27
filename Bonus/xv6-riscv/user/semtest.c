
#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  int sem = sem_create(0);
  int p[2];
  int status;
  char ready;

  if (sem < 0) {
    printf("Failed to create semaphore\n");
    exit(1);
  }

  if (pipe(p) < 0) {
    printf("Pipe creation failed\n");
    exit(1);
  }

  int pid = fork();

  if (pid < 0) {
    printf("Fork failed\n");
    exit(1);
  }

  if (pid == 0) {
    // Child process.
    close(p[0]);

    printf("Child: waiting for semaphore...\n");

    // Tell the parent we're about to wait.
    write(p[1], "x", 1);
    close(p[1]);

    sem_wait(sem);

    printf("Child: semaphore acquired! Resuming.\n");
    exit(0);
  } else {
    // Parent process.
    close(p[1]);

    // Wait until the child announces it's ready.
    read(p[0], &ready, 1);
    close(p[0]);

    printf("Parent: signaling semaphore.\n");
    sem_signal(sem);

    wait(&status);

    printf("Parent: child finished.\n");
  }

  exit(0);
}
