#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/riscv.h"
#include "kernel/fcntl.h"
#include "kernel/param.h"
#include "kernel/fs.h"
#include "user/user.h"

#define NUM_THREADS 3
#define ITERATIONS 10000

int passed = 0;
int failed = 0;
int skipped = 0;

volatile int shared_counter = 0;
int semaphore_id;

// Independent stacks for each worker.
char stacks[NUM_THREADS][PGSIZE]
  __attribute__((aligned(PGSIZE)));

int worker_ids[NUM_THREADS];


// ==========================================
// TEST REPORTING
// ==========================================

void
report(char *name, int success)
{
  if (success) {
    printf("[PASS] %s\n", name);
    passed++;
  } else {
    printf("[FAIL] %s\n", name);
    failed++;
  }
}

void
section(char *name)
{
  printf("\n================================\n");
  printf("%s\n", name);
  printf("================================\n");
}


// ==========================================
// MODIFICATION 1: FCFS SCHEDULING
// ==========================================

void
test_fcfs(void)
{
  section("TEST 1: FCFS SCHEDULING");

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

      // Simulate CPU-bound work.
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


// ==========================================
// MODIFICATION 2: SEMAPHORES
// ==========================================

void
test_semaphores(void)
{
  section("TEST 2: SEMAPHORES");

  semaphore_id = sem_create(1);

  report("Semaphore creation", semaphore_id >= 0);

  if (semaphore_id < 0)
    return;

  int result = sem_wait(semaphore_id);

  report("Semaphore acquisition", result >= 0);

  if (result < 0)
    return;

  result = sem_signal(semaphore_id);

  report("Semaphore release", result >= 0);
}


// ==========================================
// MODIFICATION 3: MULTITHREADING
// ==========================================

volatile int shared_values[NUM_THREADS];

void
thread_worker(void *arg)
{
  int id = *(int *)arg;

  shared_values[id] = (id + 1) * 100;

  thread_exit();
}

void
test_threads(void)
{
  section("TEST 3: MULTITHREADING");

  int created = 0;
  int joined = 0;
  int success = 1;

  for (int i = 0; i < NUM_THREADS; i++) {
    worker_ids[i] = i;
    shared_values[i] = 0;
  }

  for (int i = 0; i < NUM_THREADS; i++) {
    int tid = clone(thread_worker,
                    &worker_ids[i],
                    stacks[i]);

    if (tid < 0)
      break;

    printf("Created worker %d, TID: %d\n",
           i + 1, tid);

    created++;
  }

  for (int i = 0; i < created; i++) {
    if (join() >= 0)
      joined++;
  }

  report("Multiple thread creation",
         created == NUM_THREADS);

  report("Thread joining",
         joined == created && created == NUM_THREADS);

  for (int i = 0; i < NUM_THREADS; i++) {
    printf("Shared value %d: %d\n",
           i + 1, shared_values[i]);

    if (shared_values[i] != (i + 1) * 100)
      success = 0;
  }

  report("Shared memory modification", success);
}


// ==========================================
// MODIFICATION 4: RESERVED
// ==========================================

void test_modification_four(void)
{
  section("TEST 4: FIFO BUFFER CACHE");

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

  report("Data integrity after buffer replacement", success);
  report("File cleanup", unlink("fifo_test") == 0);
}


// ==========================================
// INTEGRATION TEST
// FCFS + SEMAPHORES + MULTITHREADING
// ==========================================

volatile int worker_errors[NUM_THREADS];

void
integration_worker(void *arg)
{
  int id = *(int *)arg;

  for (int i = 0; i < ITERATIONS; i++) {

    if (sem_wait(semaphore_id) < 0) {
      worker_errors[id] = 1;
      thread_exit();
    }

    // Critical section.
    shared_counter++;

    if (sem_signal(semaphore_id) < 0) {
      worker_errors[id] = 1;
      thread_exit();
    }
  }

  thread_exit();
}

void
test_integration(void)
{
  section("TEST 5: INTEGRATION");

  int created = 0;
  int joined = 0;
  int success = 1;

  shared_counter = 0;

  if (semaphore_id < 0) {
    report("Integration semaphore", 0);
    return;
  }

  for (int i = 0; i < NUM_THREADS; i++) {
    worker_ids[i] = i;
    worker_errors[i] = 0;
  }

  printf("Workers: %d\n", NUM_THREADS);
  printf("Iterations per worker: %d\n", ITERATIONS);

  for (int i = 0; i < NUM_THREADS; i++) {
    int tid = clone(integration_worker,
                    &worker_ids[i],
                    stacks[i]);

    if (tid < 0)
      break;

    created++;
  }

  for (int i = 0; i < created; i++) {
    if (join() >= 0)
      joined++;
  }

  for (int i = 0; i < NUM_THREADS; i++) {
    if (worker_errors[i])
      success = 0;
  }

  int expected = NUM_THREADS * ITERATIONS;

  printf("Expected counter: %d\n", expected);
  printf("Actual counter:   %d\n", shared_counter);

  report("Integration thread creation",
         created == NUM_THREADS);

  report("Integration thread completion",
         joined == NUM_THREADS);

  report("Semaphore-protected shared counter",
         success && shared_counter == expected);
}


// ==========================================
// MAIN TEST SUITE
// ==========================================

int
main(int argc, char *argv[])
{
  printf("\n================================\n");
  printf("  XV6 OS MODIFICATION TEST SUITE\n");
  printf("================================\n");

  test_fcfs();
  test_semaphores();
  test_threads();
  test_modification_four();
  test_integration();

  section("FINAL RESULTS");

  printf("Passed:  %d\n", passed);
  printf("Failed:  %d\n", failed);
  printf("Skipped: %d\n", skipped);

  if (failed == 0)
    printf("ALL IMPLEMENTED TESTS PASSED!\n");
  else
    printf("TEST SUITE FAILED!\n");

  exit(failed != 0);
}