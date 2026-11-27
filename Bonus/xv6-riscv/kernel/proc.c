#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"

struct cpu cpus[NCPU];

struct proc proc[NPROC];

struct proc *initproc;

int nextpid = 1;
struct spinlock pid_lock;

// FCFS scheduling counter
uint64 next_ready_order = 0;
struct spinlock ready_order_lock;

extern void forkret(void);
static void freeproc(struct proc *p);

extern char trampoline[]; // trampoline.S

// helps ensure that wakeups of wait()ing
// parents are not lost. helps obey the
// memory model when using p->parent.
// must be acquired before any p->lock.
struct spinlock wait_lock;

// Allocate a page for each process's kernel stack.
// Map it high in memory, followed by an invalid
// guard page.
void
proc_mapstacks(pagetable_t kpgtbl)
{
  struct proc *p;

  for (p = proc; p < &proc[NPROC]; p++) {
    char *pa = kalloc();
    if (pa == 0)
      panic("kalloc");
    uint64 va = KSTACK((int)(p - proc));
    kvmmap(kpgtbl, va, (uint64)pa, PGSIZE, PTE_R | PTE_W);
  }
}

// initialize the proc table.
void
procinit(void)
{
  struct proc *p;

  initlock(&pid_lock, "nextpid");
  initlock(&wait_lock, "wait_lock");
  initlock(&ready_order_lock, "ready_order");
  for (p = proc; p < &proc[NPROC]; p++) {
    initlock(&p->lock, "proc");
    p->state = UNUSED;
    p->kstack = KSTACK((int)(p - proc));
  }
}

// Must be called with interrupts disabled,
// to prevent race with process being moved
// to a different CPU.
int
cpuid()
{
  int id = r_tp();
  return id;
}

// Return this CPU's cpu struct.
// Interrupts must be disabled.
struct cpu *
mycpu(void)
{
  int id = cpuid();
  struct cpu *c = &cpus[id];
  return c;
}

// Return the current struct proc *, or zero if none.
struct proc *
myproc(void)
{
  push_off();
  struct cpu *c = mycpu();
  struct proc *p = c->proc;
  pop_off();
  return p;
}

int
allocpid()
{
  int pid;

  acquire(&pid_lock);
  pid = nextpid;
  nextpid = nextpid + 1;
  release(&pid_lock);

  return pid;
}

// Allocate and initialize a virtual memory space.
static struct vmspace *
allocvmspace(void)
{
  struct vmspace *vm;

  vm = (struct vmspace *)kalloc();
  if (vm == 0)
    return 0;

  memset(vm, 0, sizeof(*vm));
  initlock(&vm->lock, "vmspace");
  vm->refcount = 1;

  return vm;
}

// Release a reference to a virtual memory space.
static void
freevmspace(struct vmspace *vm)
{
  if (vm == 0)
    return;

  acquire(&vm->lock);
  vm->refcount--;

  if (vm->refcount == 0) {
    pagetable_t pagetable = vm->pagetable;
    uint64 sz = vm->sz;
    release(&vm->lock);

    if (pagetable)
      proc_freepagetable(pagetable, sz);

    kfree((void *)vm);
    return;
  }

  release(&vm->lock);
}

// Look in the process table for an UNUSED proc.
// If found, initialize state required to run in the kernel,
// and return with p->lock held.
// If there are no free procs, or a memory allocation fails, return 0.
static struct proc *
allocproc(void)
{
  struct proc *p;

  for (p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);
    if (p->state == UNUSED) {
      goto found;
    } else {
      release(&p->lock);
    }
  }
  return 0;

found:

  p->pid = allocpid();

  p->state = USED;

  p->vmspace = 0;
  // Initialize thread metadata.

  p->is_thread = 0;

  p->thread_group = p;

  p->trapframe_va = TRAPFRAME_BASE + (p - proc) * PGSIZE;

  p->trapframe_mapped = 0;

  // Allocate a trapframe page.
  if ((p->trapframe = (struct trapframe *)kalloc()) == 0) {
    freeproc(p);
    release(&p->lock);
    return 0;
  }

  memset(p->trapframe, 0, PGSIZE);

  // Set up new context to start executing at forkret,
  // which returns to user space.
  memset(&p->context, 0, sizeof(p->context));
  p->context.ra = (uint64)forkret;
  p->context.sp = p->kstack + PGSIZE;

  return p;
}

// free a proc structure and the data hanging from it,
// including user pages.
// p->lock must be held.
static void
freeproc(struct proc *p)
{
  if (p->trapframe_mapped && p->vmspace) {
    acquire(&p->vmspace->lock);

    uvmunmap(p->vmspace->pagetable,
             p->trapframe_va, 1, 0);

    p->trapframe_mapped = 0;

    release(&p->vmspace->lock);
  }

  if (p->trapframe)
    kfree((void *)p->trapframe);

  p->trapframe = 0;

  if (p->vmspace)
    freevmspace(p->vmspace);

  p->vmspace = 0;
  p->pid = 0;
  p->name[0] = 0;
  p->chan = 0;
  p->killed = 0;
  p->xstate = 0;
  p->parent = 0;
  p->ready_order = 0;
  // Reset thread metadata.
  p->is_thread = 0;
  p->thread_group = 0;
  p->state = UNUSED;
}

// Create a user page table for a given process, with no user memory,
// but with trampoline and trapframe pages.
pagetable_t
proc_pagetable(struct proc *p)
{
  pagetable_t pagetable;

  // Create a new page table.
  pagetable = uvmcreate();
  if (pagetable == 0)
    return 0;

  // Map the trampoline code.
  if (mappages(pagetable, TRAMPOLINE, PGSIZE,
               (uint64)trampoline, PTE_R | PTE_X) < 0) {
    uvmfree(pagetable, 0);
    return 0;
  }

  // Map this process's trapframe.
  if (mappages(pagetable, p->trapframe_va, PGSIZE,
               (uint64)(p->trapframe), PTE_R | PTE_W) < 0) {
    uvmunmap(pagetable, TRAMPOLINE, 1, 0);
    uvmfree(pagetable, 0);
    return 0;
  }

  p->trapframe_mapped = 1;

  return pagetable;
}

// Free a process's page table, and free the
// physical memory it refers to.
void
proc_freepagetable(pagetable_t pagetable, uint64 sz)
{
  uvmunmap(pagetable, TRAMPOLINE, 1, 0);
  uvmfree(pagetable, sz);
}

// Mark a process as runnable and assign its FCFS queue position.
// The caller must hold p->lock.
static void
make_runnable(struct proc *p)
{
  acquire(&ready_order_lock);
  p->ready_order = next_ready_order;
  next_ready_order++;
  release(&ready_order_lock);

  p->state = RUNNABLE;
}

// Set up first user process.
// Set up first user process.
void
userinit(void)
{
  struct proc *p;

  p = allocproc();

  if (p == 0)
    panic("userinit: allocproc");

  initproc = p;

  p->vmspace = allocvmspace();

  if (p->vmspace == 0)
    panic("userinit: allocvmspace");

  p->vmspace->pagetable = proc_pagetable(p);

  if (p->vmspace->pagetable == 0)
    panic("userinit: proc_pagetable");

  p->vmspace->sz = 0;

  p->cwd = namei("/");

  make_runnable(p);

  release(&p->lock);
}

// Grow or shrink user memory by n bytes.
// Return 0 on success, -1 on failure.

int
growproc(int n)
{
  uint64 sz;
  struct proc *p = myproc();
  struct vmspace *vm = p->vmspace;

  acquire(&vm->lock);

  sz = vm->sz;

  if (n > 0) {
    if (sz + (uint64)n < sz ||
        sz + (uint64)n > TRAPFRAME_BASE) {
      release(&vm->lock);
      return -1;
    }

    sz = uvmalloc(vm->pagetable, sz,
                  sz + (uint64)n, PTE_W);

    if (sz == 0) {
      release(&vm->lock);
      return -1;
    }
  } else if (n < 0) {
    uint64 amount = (uint64)(-((long)n));

    if (amount > sz) {
      release(&vm->lock);
      return -1;
    }

    sz = uvmdealloc(vm->pagetable, sz, sz - amount);
  }

  vm->sz = sz;

  release(&vm->lock);
  return 0;
}


// Create a new process, copying the parent.
// Sets up child kernel stack to return as if from fork() system call.

// Create a new process, copying the parent.
// Sets up child kernel stack to return as if from fork() system call.
int
kfork(void)
{
  int i, pid;
  struct proc *np;
  struct proc *p = myproc();

  // Allocate process.
  if ((np = allocproc()) == 0) {
    return -1;
  }

  // Create a separate address space for the child.
  np->vmspace = allocvmspace();

  if (np->vmspace == 0) {
    freeproc(np);
    release(&np->lock);
    return -1;
  }

  // Create the child's page table.
  np->vmspace->pagetable = proc_pagetable(np);

  if (np->vmspace->pagetable == 0) {
    freeproc(np);
    release(&np->lock);
    return -1;
  }

  // Copy the parent's user memory into the child.
  acquire(&p->vmspace->lock);

  uint64 parentsz = p->vmspace->sz;

  if (uvmcopy(p->vmspace->pagetable,
              np->vmspace->pagetable,
              parentsz) < 0) {
    release(&p->vmspace->lock);
    freeproc(np);
    release(&np->lock);
    return -1;
  }

  np->vmspace->sz = parentsz;

  release(&p->vmspace->lock);

  // Copy saved user registers.
  *(np->trapframe) = *(p->trapframe);

  // Cause fork to return 0 in the child.
  np->trapframe->a0 = 0;

  // Increment reference counts on open file descriptors.
  for (i = 0; i < NOFILE; i++)
    if (p->ofile[i])
      np->ofile[i] = filedup(p->ofile[i]);

  np->cwd = idup(p->cwd);

  safestrcpy(np->name, p->name, sizeof(p->name));

  pid = np->pid;

  release(&np->lock);

  acquire(&wait_lock);
  np->parent = p;
  release(&wait_lock);

  acquire(&np->lock);
  make_runnable(np);
  release(&np->lock);

  return pid;
}

// Create a thread sharing the parent's address space.
int
kclone(uint64 fn, uint64 arg, uint64 stack)
{
  int i, pid;
  struct proc *np;
  struct proc *p = myproc();
  struct vmspace *vm = p->vmspace;

  // Initially, only allow the main thread to create threads.
  if (p->is_thread)
    return -1;

  // Allocate a new process table entry.
  if ((np = allocproc()) == 0)
    return -1;

  acquire(&vm->lock);

  // Validate the function and stack addresses.
  if (vm->execing ||
      fn >= vm->sz ||
      stack == 0 ||
      stack % PGSIZE != 0 ||
      stack >= vm->sz ||
      vm->sz - stack < PGSIZE) {
    goto bad;
  }

  pte_t *codepte = walk(vm->pagetable, fn, 0);
  pte_t *stackpte = walk(vm->pagetable, stack, 0);

  if (codepte == 0 ||
      (*codepte & (PTE_V | PTE_U | PTE_X)) !=
      (PTE_V | PTE_U | PTE_X) ||
      stackpte == 0 ||
      (*stackpte & (PTE_V | PTE_U | PTE_W)) !=
      (PTE_V | PTE_U | PTE_W)) {
    goto bad;
  }

  // Map the new thread's individual trapframe.
  if (mappages(vm->pagetable,
               np->trapframe_va,
               PGSIZE,
               (uint64)np->trapframe,
               PTE_R | PTE_W) < 0) {
    goto bad;
  }

  // Share the parent's virtual memory.
  np->vmspace = vm;
  np->trapframe_mapped = 1;
  vm->refcount++;

  release(&vm->lock);

  // Identify this process table entry as a thread.
  np->is_thread = 1;
  np->thread_group = p;

  // Initialize the thread's user registers.
  *(np->trapframe) = *(p->trapframe);

  np->trapframe->epc = fn;
  np->trapframe->sp = stack + PGSIZE;
  np->trapframe->a0 = arg;
  np->trapframe->ra = 0;

  // Duplicate references to open files.
  for (i = 0; i < NOFILE; i++) {
    if (p->ofile[i])
      np->ofile[i] = filedup(p->ofile[i]);
  }

  np->cwd = idup(p->cwd);

  safestrcpy(np->name, p->name, sizeof(np->name));

  pid = np->pid;

  release(&np->lock);

  // Establish the parent relationship.
  acquire(&wait_lock);
  np->parent = p;
  release(&wait_lock);

  // Add the thread to the FCFS scheduling queue.
  acquire(&np->lock);
  make_runnable(np);
  release(&np->lock);

  return pid;

bad:
  release(&vm->lock);
  freeproc(np);
  release(&np->lock);
  return -1;
}

// Pass p's abandoned children to init.
// Caller must hold wait_lock.
void
reparent(struct proc *p)
{
  struct proc *pp;

  for (pp = proc; pp < &proc[NPROC]; pp++) {
    if (pp->parent == p) {
      pp->parent = initproc;
      wakeup(initproc);
    }
  }
}

// Exit the current process.  Does not return.
// An exited process remains in the zombie state
// until its parent calls wait().
void
kexit(int status)
{
  struct proc *p = myproc();

  if (p == initproc)
    panic("init exiting");

  // Close all open files.
  for (int fd = 0; fd < NOFILE; fd++) {
    if (p->ofile[fd]) {
      struct file *f = p->ofile[fd];
      fileclose(f);
      p->ofile[fd] = 0;
    }
  }

  begin_op();
  iput(p->cwd);
  end_op();
  p->cwd = 0;

  acquire(&wait_lock);

  // Give any children to init.
  reparent(p);

  // Parent might be sleeping in wait().
  wakeup(p->parent);

  acquire(&p->lock);

  p->xstate = status;
  p->state = ZOMBIE;

  release(&wait_lock);

  // Jump into the scheduler, never to return.
  sched();
  panic("zombie exit");
}

// Terminate the calling thread.
int
kthread_exit(void)
{
  struct proc *p = myproc();

  // Only threads may use thread_exit().
  if (!p->is_thread)
    return -1;

  // Reuse the existing exit infrastructure.
  kexit(0);

  return 0;
}

// Wait for a child process to exit and return its pid.
// Return -1 if this process has no children.
int
kwait(uint64 addr)
{
  struct proc *pp;
  int havekids, pid;
  struct proc *p = myproc();

  acquire(&wait_lock);

  for (;;) {
    havekids = 0;

    for (pp = proc; pp < &proc[NPROC]; pp++) {
      if (pp->parent == p) {
        acquire(&pp->lock);

        // Threads should be reaped by join().
        // Allow init to reap abandoned threads.
        if (pp->is_thread && p != initproc) {
          release(&pp->lock);
          continue;
        }

        havekids = 1;

        if (pp->state == ZOMBIE) {
          pid = pp->pid;

          int copy_result = 0;

          if (addr != 0) {
            acquire(&p->vmspace->lock);

            copy_result = copyout(p->vmspace->pagetable,
                                  p->vmspace->sz,
                                  addr,
                                  (char *)&pp->xstate,
                                  sizeof(pp->xstate));

            release(&p->vmspace->lock);
          }

          if (copy_result < 0) {
            release(&pp->lock);
            release(&wait_lock);
            return -1;
          }

          pp->parent = 0;
          freeproc(pp);
          release(&pp->lock);
          release(&wait_lock);
          return pid;
        }

        release(&pp->lock);
      }
    }

    if (!havekids || killed(p)) {
      release(&wait_lock);
      return -1;
    }

    sleep_prepare(p);
    release(&wait_lock);
    sleep();
    acquire(&wait_lock);
  }
}

// Wait for a child thread to exit.
// Return its thread ID, or -1 on failure.
int
kjoin(void)
{
  struct proc *pp;
  struct proc *p = myproc();
  int havekids, tid;

  acquire(&wait_lock);

  for (;;) {
    havekids = 0;

    for (pp = proc; pp < &proc[NPROC]; pp++) {

      // Only consider threads belonging to this process.
      if (pp->parent == p) {
        acquire(&pp->lock);

        if (pp->is_thread &&
            pp->vmspace == p->vmspace) {

          havekids = 1;

          // Check whether the thread has finished.
          if (pp->state == ZOMBIE) {
            tid = pp->pid;

            pp->parent = 0;

            // Release the thread's resources.
            freeproc(pp);

            release(&pp->lock);
            release(&wait_lock);

            return tid;
          }
        }

        release(&pp->lock);
      }
    }

    // No threads to join, or caller has been killed.
    if (!havekids || killed(p)) {
      release(&wait_lock);
      return -1;
    }

    // Wait for a thread to finish.
    sleep_prepare(p);
    release(&wait_lock);
    sleep();
    acquire(&wait_lock);
  }
}

// Per-CPU process scheduler.
// Each CPU calls scheduler() after setting itself up.
// Scheduler never returns.  It loops, doing:
//  - choose a process to run.
//  - swtch to start running that process.
//  - eventually that process transfers control
//    via swtch back to the scheduler.
void
scheduler(void)
{
  struct proc *p;
  struct cpu *c = mycpu();

  c->proc = 0;

  for (;;) {
    intr_on();
    intr_off();

    struct proc *best = 0;
    uint64 best_order = (uint64)-1;

    // Find the runnable process that entered the queue first.
    for (p = proc; p < &proc[NPROC]; p++) {
      acquire(&p->lock);

      if (p->state == RUNNABLE && p->ready_order < best_order) {
        best = p;
        best_order = p->ready_order;
      }

      release(&p->lock);
    }

    // Run the process with the earliest queue position.
    if (best != 0) {
      acquire(&best->lock);

      // Confirm it is still runnable before switching to it.
      if (best->state == RUNNABLE &&
          best->ready_order == best_order) {
        best->state = RUNNING;
        c->proc = best;

        swtch(&c->context, &best->context);

        mycpu()->intena = 0;
        c->proc = 0;
      }

      release(&best->lock);
    } else {
      asm volatile("wfi");
    }
  }
}

// Switch to scheduler.  Must hold only p->lock
// and have changed proc->state. Saves and restores
// intena because intena is a property of this
// kernel thread, not this CPU. It should
// be proc->intena and proc->noff, but that would
// break in the few places where a lock is held but
// there's no process.
void
sched(void)
{
  int intena;
  struct proc *p = myproc();

  if (!holding(&p->lock))
    panic("sched p->lock");
  if (mycpu()->noff != 1)
    panic("sched locks");
  if (p->state == RUNNING)
    panic("sched RUNNING");
  if (intr_get())
    panic("sched interruptible");

  intena = mycpu()->intena;
  swtch(&p->context, &mycpu()->context);
  mycpu()->intena = intena;
}

// Give up the CPU for one scheduling round.
void
yield(void)
{
  struct proc *p = myproc();
  acquire(&p->lock);
  make_runnable(p);
  sched();
  release(&p->lock);
}

// A fork child's very first scheduling by scheduler()
// will swtch to forkret.
void
forkret(void)
{
  extern char userret[];
  static int first = 1;
  struct proc *p = myproc();

  // Still holding p->lock from scheduler.
  release(&p->lock);

  if (first) {
    first = 0;

    // File system initialization must be run in the context of a
    // regular process (e.g., because it calls sleep), and thus cannot
    // be run from main().
    fsinit(ROOTDEV);

    // We can invoke kexec() now that file system is initialized.
    // Put the return value (argc) of kexec into a0.
    p->trapframe->a0 = kexec("/init", (char *[]){"/init", 0});
    if (p->trapframe->a0 == -1) {
      panic("exec");
    }
  }

  // return to user space, mimicing usertrap()'s return.
  prepare_return();
  acquire(&p->vmspace->lock);
  uint64 satp = MAKE_SATP(p->vmspace->pagetable);
  release(&p->vmspace->lock);
  uint64 trampoline_userret = TRAMPOLINE + (userret - trampoline);
  ((void (*)(uint64))trampoline_userret)(satp);
}

// Register current process as waiting for wakeups on chan.
void
sleep_prepare(void *chan)
{
  struct proc *p = myproc();

  acquire(&p->lock);
  if (chan == 0)
    panic("sleep_prepare: zero chan");
  p->chan = chan;
  release(&p->lock);
}

// Put the thread to sleep.  Assumes sleep_prepare() was called before.
// If the channel registered by sleep_prepare() has been woken up in
// the meantime, do not go to sleep, and instead return immediately.
void
sleep(void)
{
  struct proc *p = myproc();

  acquire(&p->lock);
  if (p->chan != 0) {
    p->state = SLEEPING;
    sched();
  }
  release(&p->lock);
}

// Wake up all processes sleeping on channel chan.
void
wakeup(void *chan)
{
  struct proc *p;

  for (p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);
    if (p->chan == chan) {
      // If the process is waiting for wakeups on this channel,
      // signal that the wakeup happened by clearing p->chan.
      p->chan = 0;

      // If this waiting process has gotten so far as to actually
      // go to sleep, also set it back to RUNNING.
      if (p->state == SLEEPING) {
        make_runnable(p);
      }
    }
    release(&p->lock);
  }
}

// Kill the process with the given pid.
// The victim won't exit until it tries to return
// to user space (see usertrap() in trap.c).
int
kkill(int pid)
{
  struct proc *p;

  if (pid == 0)
    return -1;

  for (p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);
    if (p->pid == pid) {
      p->killed = 1;
      if (p->state == SLEEPING) {
        // Wake process from sleep().
        make_runnable(p);
      }
      release(&p->lock);
      return 0;
    }
    release(&p->lock);
  }
  return -1;
}

void
setkilled(struct proc *p)
{
  acquire(&p->lock);
  p->killed = 1;
  release(&p->lock);
}

int
killed(struct proc *p)
{
  int k;

  acquire(&p->lock);
  k = p->killed;
  release(&p->lock);
  return k;
}

// Copy to either a user address, or kernel address,
// depending on usr_dst.
// Returns 0 on success, -1 on error.
int
either_copyout(int user_dst, uint64 dst, void *src, uint64 len)
{
  struct proc *p = myproc();

  if (user_dst) {
    acquire(&p->vmspace->lock);

    int result = copyout(p->vmspace->pagetable,
                         p->vmspace->sz,
                         dst, src, len);

    release(&p->vmspace->lock);
    return result;
  } else {
    memmove((char *)dst, src, len);
    return 0;
  }
}

// Copy from either a user address, or kernel address,
// depending on usr_src.
// Returns 0 on success, -1 on error.
int
either_copyin(void *dst, int user_src, uint64 src, uint64 len)
{
  struct proc *p = myproc();

  if (user_src) {
    acquire(&p->vmspace->lock);

    int result = copyin(p->vmspace->pagetable,
                        p->vmspace->sz,
                        dst, src, len);

    release(&p->vmspace->lock);
    return result;
  } else {
    memmove(dst, (char *)src, len);
    return 0;
  }
}

// Print a process listing to console.  For debugging.
// Runs when user types ^P on console.
// No lock to avoid wedging a stuck machine further.
void
procdump(void)
{
  static char *states[] = {
    // clang-format off
    [UNUSED]    = "unused",
    [USED]      = "used",
    [SLEEPING]  = "sleep ",
    [RUNNABLE]  = "runble",
    [RUNNING]   = "run   ",
    [ZOMBIE]    = "zombie"
    // clang-format on
  };
  struct proc *p;
  char *state;

  printk("\n");
  for (p = proc; p < &proc[NPROC]; p++) {
    if (p->state == UNUSED)
      continue;
    if (p->state >= 0 && p->state < NELEM(states) && states[p->state])
      state = states[p->state];
    else
      state = "???";
    printk("%d %s %s", p->pid, state, p->name);
    printk("\n");
  }
}
