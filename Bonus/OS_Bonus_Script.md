# First Come First Serve Scheduling 

## The First Modification 


### Proc.h 

- Added “uint64 ready_order;” to the proc structure.  

- This gives a scheduler order to everything that arrives 

- Every process has its own structure, so this is why it is added to the process structure 



### Proc.c 

- Added next_ready_order 

- This maintains the queue 

- Process A becomes runnable. It receives 0. Counter increments to 1. Process B becomes runnable. It receives 1. Counter increments to 2, etc. 

- Added ready_order_lock 

- This ensures only one CPU can access the same queue position at a time.  

- Added initlock() 

- This simply initializes the lock we created. 

- Added make_runnable() 

- Most important addition 

- Assigns a process a queue position, then changes its status to runnable 

- This is the order: 

- Locks the counter 

- Gives the process a position 

- Increments the counter for the next process 

- Releases the lock 

- Changed “p -> state = RUNNABLE” to “make_runnable(p)” 

- Every process needs a queue position 

- Run it through the function that already does this 

- The meat and potatoes: Changed the whole scheduler function 

- Key variables are “best” and “best_order” 

- Best stores process that should run next 

- Best_order stores that process’s position in the queue 

- That is initialized to the largest possible unsigned int so realistically the whole queue will be within it  

- Then we scan the whole process table, checking every process and only selecting ones with the RUNNABLE status 

- If we found a process, we acquire its lock again 

- Then we verify the process is still runnable and it is in the queue spot we believed it was supposed to be in 

- Finally, we switch RUNNABLE to RUNNING, the CPU records which process it is executing, and then swtch() switches execution from the scheduler to the selected process 


### Trap.c 

- Only thing in here was removing the scheduler time requirement 

- Commented out yield() 


### Summary 

How does the scheduler know which process arrived first? 

- Each process has a ready_order value assigned by the shared next_ready_order counter. 

Why do we need a spinlock? 

- To protect the shared counter from simultaneous updates. 

How does the scheduler select the next process? 

- It scans all processes and selects the RUNNABLE process with the smallest ready_order. 

Why did we remove the timer-triggered yield() calls? 

- To prevent timer interrupts from preempting the currently running process. 

What happens when a process blocks and wakes up? 

- It receives a new queue position when it becomes RUNNABLE again, placing it at the back of the queue. 

--------------------------------------------------------------------------------------------------------------------
 

# Adding a Semaphore: Process Synchronization 

## The Second Modification 


### Semaphore.c 

- A new file created 

- Defines semaphore, which stores its value, lock, and allocation status 

- Maintains the kernel’s current collection of semaphores 

- Added ksem_create, signal, and wait functions 

- Ksem is kernel semaphore 

- Create() creates a semaphore with an initial value and returns its identifier 

- Wait() attempts to acquire the semaphore and if the value is 0, the process is put to sleep until it is available 

- Signal() increments the semaphore’s value and wakes a process if there is one sleeping 

- Uses locks to prevent semaphores from being accessed by multiple processes 

- Uses the already implemented sleep and wakeup functions 


### Defs.h 

- Added the new semaphore functions to this file, which simply declares the headers of the functions used 


### Main.c 

- Added seminit() to this file, initializing the semaphore 

- Assigns unique identifiers to semaphore creation, waiting, and signaling 

- Programs use this to request semaphore operations 


### Syscall.h 

- Added the system call handler functions for semaphore operations 

- Assigns unique identifiers to semaphore creation 

- Allows users to access semaphores through system calls 


### Sysproc.c 

- Added the semaphore create, wait, and signal functions 

- These functions receive requests from user programs 

- Extract necessary arguments from the semaphore, such as identifier and initial value 

- Calls the corresponding kernel semaphore create, wait, and signal functions 

- Return the results of the kernel operations to the calling user program 


### Syscall.c 

- Added the external functions and added the create, wait, and signal functions to the system calls array 

- Allows system call dispatcher to reference the functions in sysproc.c 

- Connects each system call to its corresponding handler 

- Allows xv6 to identify and execute the correct function when a user program requests a semaphore operation 


### User.h 

- Added the semaphore calls next to the other system calls 

- Allows user programs to call the semaphore functions without needing to know their kernel implementation 

- Provides the function headers for create, wait, and signal 


### Usys.pl 

- Added the semaphore functions 

- Generates the user space assembly stubs needed to evoke the kernel system calls 

- Allows user programs to call semaphore functions 


### Summary 

- Added a basic semaphore structure, using numerical values and locks to prevent processes from accessing it when they shouldn’t. Most of this edit was linking it to other files, and allowing for communication between different files so they could communicate and use each others semaphore functionality 

 --------------------------------------------------------------------------------------------------------------------

# Kernel Level Multithreading 

## The Third Modification 


### Proc.h 

- Added a new structure called vmspace, which represents a virtual address space. 

- Stores the page table, memory size, reference count, lock, and execution replacement status. 

- The reference count keeps track of how many processes or threads are using the same virtual address space. 

- Uses a lock to protect shared virtual memory when the kernel modifies it. 

- Modified the process structure to reference vmspace instead of directly owning its page table and memory size. 

- Added is_thread to distinguish threads from ordinary processes. 

- Added thread_group to identify the original process that created the thread. 

- Added variables to track the location and mapping status of each thread's trapframe. 

- Allows multiple threads to share memory while maintaining their own execution information. 


### Proc.c 

- Contains most of the core multithreading functionality. 

- Added allocvmspace() and freevmspace() to allocate and release virtual address spaces. 

- Uses reference counting to prevent shared memory from being freed while another thread is still using it. 

- Modified allocproc() to initialize thread-related variables and assign unique trapframe addresses. 

- Modified freeproc() to release individual thread resources without unnecessarily destroying shared memory. 

- Modified proc_pagetable() and proc_freepagetable() to accommodate individual trapframes. 

- Modified userinit() to use the new virtual memory structure. 

- Modified growproc() to operate on the shared virtual address space. 

- Modified kfork() so ordinary processes still receive independent copies of memory. 

- Added kclone(), which creates a thread that shares the original process's virtual address space. 

- Clone assigns the thread its own stack, trapframe, identifier, starting function, and function argument. 

- Clone makes the newly created thread runnable using the existing scheduler. 

- Added kjoin(), which waits for a thread to finish executing and releases its remaining resources. 

- Added kthread_exit(), which terminates the calling thread using the existing kernel exit functionality. 

- Modified kwait() to distinguish between child processes and threads. 

- Modified memory-copying functions to use the shared virtual memory structure. 

- Uses the existing sleep and wakeup functions to allow processes to wait for threads to finish. 

- Allows the existing FCFS scheduler to schedule threads without requiring a separate thread scheduler. 


### Memlayout.h 

- Modified the virtual memory layout to support multiple trapframes. 

- Replaced the original fixed TRAPFRAME address with TRAPFRAME_BASE. 

- Reserves enough virtual memory addresses for each possible process or thread to have its own trapframe. 

- Prevents threads sharing a page table from overwriting each other's trapframes. 

- Establishes a boundary between ordinary user memory and reserved trapframe memory. 


### Trampoline.S 

- Modified the assembly code responsible for switching between user space and kernel space. 

- Previously, xv6 used a single fixed trapframe address within each process's page table. 

- Since threads share page tables, each thread now needs its own trapframe address. 

- Modified uservec to retrieve the current thread's trapframe address using the sscratch register. 

- Modified userret to restore registers from the correct thread's trapframe. 

- Preserves each thread's individual registers, stack pointer, and execution state. 

- Allows threads to enter and leave kernel space without overwriting each other's saved registers. 


### Trap.c 

- Modified trap handling to use the new shared virtual memory structure. 

- Modified page fault handling to reference the shared page table and memory size. 

- Uses locks when handling changes to shared virtual memory. 

- Modified prepare_return() to store the current thread's trapframe address in the sscratch register. 

- Allows the trampoline to identify which thread is entering or leaving kernel space. 

- Ensures the correct shared page table is used when returning to user space. 

- Retains the previously implemented nonpreemptive FCFS scheduling behavior. 


### Exec.c 

- Modified kexec() to support the new virtual memory structure. 

- Prevents a process from replacing its virtual address space while other threads still reference it. 

- Uses the execing variable to indicate that an address space is being replaced. 

- Creates a new vmspace structure when loading a new executable. 

- Initializes the new virtual address space with its own page table, memory size, lock, and reference count. 

- Removes the old trapframe mapping before destroying the previous address space. 

- Releases the previous virtual address space after successfully loading the new program. 

- Performs cleanup if loading the new program fails. 

- Prevents exec() from destroying memory that other threads are still using. 


### Vm.c 

- Contains the underlying virtual memory management functions. 

- Supports copying information between user space and kernel space using a specified page table and memory size. 

- Uses copyin(), copyout(), and copyinstr() to transfer information. 

- Supports lazy memory allocation through vmfault(), which allocates physical memory when needed. 

- Allows multiple threads to operate using the same page table. 

- The existing memory management functions were largely reused, with locking handled by the calling kernel functions. 


### Sysfile.c 

- Modified file-related operations to accommodate shared virtual memory. 

- Modified sys_pipe() to reference the new vmspace structure. 

- Uses the shared page table and memory size when copying pipe identifiers into user memory. 

- Uses locks to protect the shared virtual memory during these operations. 

- Allows threads to continue using existing file and pipe functionality. 


### Defs.h 

- Added the new kernel multithreading function declarations. 

- Added kclone(), kjoin(), and kthread_exit(). 

- Allows other kernel files to reference and execute these functions. 

- Connects the multithreading functions in proc.c to their system call handlers. 


### Syscall.h 

- Assigned clone() identifier 26. 

- Assigned join() identifier 27. 

- Assigned thread_exit() identifier 28. 

- Allows user programs to request multithreading operations through system calls. 


### Sysproc.c 

- Added the system call handlers for thread creation, joining, and termination. 

- Added sys_clone(), sys_join(), and sys_thread_exit(). 

- Extracts the necessary arguments from user programs, such as the starting function, function argument, and stack address. 

- Calls the corresponding kernel functions in proc.c. 

- Returns the results of the kernel operations to the calling user program. 

- Modified sys_sbrk() to use the shared virtual memory structure. 

- Uses locks when modifying the size of the shared virtual address space. 

- Prevents memory expansion from overlapping reserved trapframe addresses. 


### Syscall.c 

- Added external function declarations for the three multithreading system call handlers. 

- Added the clone, join, and thread exit functions to the system calls array. 

- Connects each system call identifier to its corresponding handler in sysproc.c. 

- Allows xv6 to identify and execute the correct multithreading operation. 

- Modified fetchaddr() and fetchstr() to retrieve information from the shared virtual address space. 

- Uses locks when accessing the shared page table during these operations. 


### User.h 

- Added the multithreading functions alongside the other user system calls. 

- Provides the function headers for clone(), join(), and thread_exit(). 

- Allows user programs to create, join, and terminate threads without needing to know their kernel implementation. 


### Usys.pl 

- Added the three multithreading system calls. 

- Generates the user-space assembly stubs necessary to invoke the kernel system calls. 

- Allows user programs to communicate with the kernel when requesting multithreading operations. 


### Usertests.c 

- Modified existing memory allocation tests to reference TRAPFRAME_BASE instead of TRAPFRAME. 

- Accounts for the additional memory addresses reserved for multiple trapframes. 

- Maintains compatibility between the existing test programs and the modified virtual memory layout 


### Summary 

- Added a basic kernel-level multithreading implementation by restructuring how xv6 manages processes and virtual memory. Previously, each process maintained its own independent virtual address space. The new implementation allows multiple threads to share a virtual address space while maintaining their own stacks, registers, identifiers, and execution states. 

 --------------------------------------------------------------------------------------------------------------------
 
# First In, First Out Buffering 

## The Fourth Modification 


### Bio.c 

- Changed the buffer replacement policy from Least Recently Used (LRU) to First In, First Out (FIFO). 

- Modified bget() to select the oldest available buffer when a requested block is not already cached. 

- Moved the linked-list repositioning logic from brelse() to bget(). 

- When a buffer is assigned to a new disk block, it is moved to the front of the linked list. 

- Modified brelse() so that releasing a buffer no longer changes its position in the linked list. 

- Preserved reference counting and locking to ensure that buffers currently in use cannot be replaced. 

- Temporarily added debugging statements to observe cache hits and buffer replacements. These were removed after testing. 


### Buf.h 

- Updated the comments describing the linked list from LRU to FIFO. 

- No new variables or structural changes were necessary because the existing doubly linked list supports FIFO ordering. 


### Summary 

- The original xv6 operating system used a Least Recently Used (LRU) buffer replacement policy. This was changed to a First In, First Out (FIFO) replacement policy, which replaces the oldest available buffer regardless of how recently it was accessed.
- 
--------------------------------------------------------------------------------------------------------------------

# How to test for yourself

Once you have the files, make sure you are in the xv6-riscv folder for either the modified or the original and then run:

**make qemu**

Once the OS loads, simply type

**ostest** 

and then hit enter. It should run the tests and give you an output.
