# Test Results – Original 

```text

================================ 

  XV6 ORIGINAL OS TEST SUITE 

================================ 

  
================================ 

TEST 1: CPU SCHEDULING 

================================ 

Scheduling policy: Round Robin 

[SKIP] FCFS scheduling: Does not have 

ChilCdh Cih1 lriudnnl ing. 2PId  D3:r  4urn 

nunning. PID:i n5g 

. PID: 6 

[PASS] Process scheduling and completion 

  
================================ 

TEST 2: SEMAPHORES 

================================ 

[SKIP] Semaphore creation: Does not have 

[SKIP] Semaphore acquisition: Does not have 

[SKIP] Semaphore release: Does not have 

  
================================ 

TEST 3: MULTITHREADING 

================================ 

[SKIP] Multiple thread creation: Does not have 

[SKIP] Thread joining: Does not have 

[SKIP] Shared memory modification: Does not have 

  
================================ 

TEST 4: BUFFER CACHE 

================================ 

Buffer replacement policy: LRU 

[SKIP] FIFO buffer replacement: Does not have 

[PASS] File creation 

Buffer cache capacity: 30 blocks 

Attempted blocks written: 60 

[PASS] Writing beyond buffer cache capacity 

[PASS] File reopening 

[PASS] Data integrity after buffer replacement 

[PASS] File cleanup 

  
================================ 

TEST 5: INTEGRATION 

================================ 

[SKIP] Integration thread creation: Does not have 

[SKIP] Integration thread completion: Does not have 

[SKIP] Semaphore-protected shared counter: Does not have 

  
================================ 

FINAL RESULTS 

================================ 

Passed:  6 

Failed:  0 

Skipped: 11 

ALL AVAILABLE TESTS PASSED! 
```
----------------------------------------------------------------------------------------------------

# Test Results - Modified 

```text

================================ 

  XV6 OS MODIFICATION TEST SUITE 

================================ 


================================ 

TEST 1: FCFS SCHEDULING 

================================ 

Child Chi1l dCrh uin2n rlduinn nig. ngPI.D3  :P runIn4D:i 

ng 5 

. PID: 6 

[PASS] Process scheduling and completion 


================================ 

TEST 2: SEMAPHORES 

================================ 

[PASS] Semaphore creation 

[PASS] Semaphore acquisition 

[PASS] Semaphore release 


================================ 

TEST 3: MULTITHREADING 

================================ 

Created worker 1, TID: 7 

Created worker 2, TID: 8 

Created worker 3, TID: 9 

[PASS] Multiple thread creation 

[PASS] Thread joining 

Shared value 1: 100 

Shared value 2: 200 

Shared value 3: 300 

[PASS] Shared memory modification 

  
================================ 

TEST 4: FIFO BUFFER CACHE 

================================ 

[PASS] File creation 

Buffer cache capacity: 30 blocks 

Attempted blocks written: 60 

[PASS] Writing beyond buffer cache capacity 

[PASS] File reopening 

[PASS] Data integrity after buffer replacement 

[PASS] File cleanup 

  
================================ 

TEST 5: INTEGRATION 

================================ 

Workers: 3 

Iterations per worker: 10000 

Expected counter: 30000 

Actual counter:   30000 

[PASS] Integration thread creation 

[PASS] Integration thread completion 

[PASS] Semaphore-protected shared counter 

  
================================ 

FINAL RESULTS 

================================ 

Passed:  15 

Failed:  0 

Skipped: 0 

ALL IMPLEMENTED TESTS PASSED! 

```
