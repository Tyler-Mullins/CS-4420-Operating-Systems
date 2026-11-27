
#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/riscv.h"
#include "kernel/fcntl.h"
#include "kernel/param.h"
#include "kernel/fs.h"
#include "user/user.h"

int passed = 0;
int failed = 0;
int skipped = 0;

void report(char *name, int success)
{
  if (success) {
    printf("[PASS] %s\n", name);
    passed++;
  }
  else {
    printf("[FAIL] %s\n", name);
    failed++;
  }
}

void section(char *name)
{
  printf("\n================================\n");
  printf("%s\n", name);
  printf("================================\n");
}

void unavailable(char *name)
{
  printf("[SKIP] %s: Does not have\n", name);
  skipped++;
}

// TEST 1: Original scheduling
void test_scheduling(void)
{
  section("TEST 1: CPU SCHEDULING");

  printf("Scheduling policy: Round Robin\n");
  unavailable("FCFS scheduling");

  int children = 0;
  int success = 1;

  for (int i = 0; i < 3; i++) {
    int pid = fork();

    if (pid < 0) {
      success = 0;
      break;
    }

    if (pid == 0) {
      printf("Child %d running. PID: %d\n",
             i + 1, getpid());

      for (volatile int j = 0; j < 1000000; j++)
        ;

      exit(0);
    }

    children++;
  }

  for (int i = 0; i < children; i++) {
    int status;

    if (wait(&status) < 0 || status != 0)
      success = 0;
  }

  report("Process scheduling and completion",
         success && children == 3);
}

// TEST 2: Semaphores
void test_semaphores(void)
{
  section("TEST 2: SEMAPHORES");

  unavailable("Semaphore creation");
  unavailable("Semaphore acquisition");
  unavailable("Semaphore release");
}

// TEST 3: Multithreading
void test_threads(void)
{
  section("TEST 3: MULTITHREADING");

  unavailable("Multiple thread creation");
  unavailable("Thread joining");
  unavailable("Shared memory modification");
}

// TEST 4: Original buffer cache
void test_buffer_cache(void)
{
  section("TEST 4: BUFFER CACHE");

  printf("Buffer replacement policy: LRU\n");
  unavailable("FIFO buffer replacement");

  char buffer[BSIZE];
  int blocks = NBUF * 2;
  int success = 1;

  unlink("fifo_test");

  int fd = open("fifo_test", O_CREATE | O_RDWR);

  report("File creation", fd >= 0);

  if (fd < 0)
    return;

  // Write twice the capacity of the buffer cache.
  for (int i = 0; i < blocks; i++) {
    memset(buffer, i % 256, BSIZE);

    if (write(fd, buffer, BSIZE) != BSIZE) {
      success = 0;
      break;
    }
  }

  close(fd);

  printf("Buffer cache capacity: %d blocks\n", NBUF);
  printf("Attempted blocks written: %d\n", blocks);

  report("Writing beyond buffer cache capacity", success);

  // Reopen the file and verify its contents.
  fd = open("fifo_test", O_RDONLY);

  report("File reopening", fd >= 0);

  if (fd < 0) {
    unlink("fifo_test");
    return;
  }

  success = 1;

  for (int i = 0; i < blocks; i++) {
    if (read(fd, buffer, BSIZE) != BSIZE) {
      success = 0;
      break;
    }

    for (int j = 0; j < BSIZE; j++) {
      if ((unsigned char)buffer[j] != i % 256) {
        success = 0;
        break;
      }
    }

    if (!success)
      break;
  }

  close(fd);

  report("Data integrity after buffer replacement",
         success);

  report("File cleanup", unlink("fifo_test") == 0);
}

// TEST 5: Integration
void test_integration(void)
{
  section("TEST 5: INTEGRATION");

  unavailable("Integration thread creation");
  unavailable("Integration thread completion");
  unavailable("Semaphore-protected shared counter");
}

int main(int argc, char *argv[])
{
  printf("\n================================\n");
  printf("  XV6 ORIGINAL OS TEST SUITE\n");
  printf("================================\n");

  test_scheduling();
  test_semaphores();
  test_threads();
  test_buffer_cache();
  test_integration();

  section("FINAL RESULTS");

  printf("Passed:  %d\n", passed);
  printf("Failed:  %d\n", failed);
  printf("Skipped: %d\n", skipped);

  if (failed == 0)
    printf("ALL AVAILABLE TESTS PASSED!\n");
  else
    printf("TEST SUITE FAILED!\n");

  exit(failed != 0);
}
