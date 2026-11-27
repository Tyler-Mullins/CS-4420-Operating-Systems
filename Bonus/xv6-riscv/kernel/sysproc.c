#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "vm.h"

uint64
sys_exit(void)
{
  int n;
  argint(0, &n);
  kexit(n);
  return 0; // not reached
}

uint64
sys_getpid(void)
{
  return myproc()->pid;
}

uint64
sys_fork(void)
{
  return kfork();
}

uint64
sys_wait(void)
{
  uint64 p;
  argaddr(0, &p);
  return kwait(p);
}


uint64
sys_sbrk(void)
{
  uint64 addr;
  int t;
  int n;

  struct proc *p = myproc();
  struct vmspace *vm = p->vmspace;

  argint(0, &n);
  argint(1, &t);

  acquire(&vm->lock);

  addr = vm->sz;

  if (n < 0) {
    // Prevent shrinking below address zero.
    if ((uint64)(-((long)n)) > addr) {
      release(&vm->lock);
      return -1;
    }
  } else {
    // Prevent overflow and collision with reserved trapframe space.
    if (addr + (uint64)n < addr ||
        addr + (uint64)n > TRAPFRAME_BASE) {
      release(&vm->lock);
      return -1;
    }
  }

  if (t == SBRK_EAGER || n < 0) {
    uint64 new_sz;

    if (n > 0) {
      new_sz = uvmalloc(vm->pagetable, addr,
                        addr + (uint64)n, PTE_W);

      if (new_sz == 0) {
        release(&vm->lock);
        return -1;
      }
    } else {
      new_sz = uvmdealloc(vm->pagetable, addr,
                          addr - (uint64)(-((long)n)));
    }

    vm->sz = new_sz;
  } else {
    // Lazy allocation: increase the address-space size.
    vm->sz += (uint64)n;
  }

  release(&vm->lock);

  return addr;
}


uint64
sys_pause(void)
{
  int n;
  uint ticks0;

  argint(0, &n);
  if (n < 0)
    n = 0;
  acquire(&tickslock);
  ticks0 = ticks;
  while (ticks - ticks0 < n) {
    if (killed(myproc())) {
      release(&tickslock);
      return -1;
    }
    sleep_prepare(&ticks);
    release(&tickslock);
    sleep();
    acquire(&tickslock);
  }
  release(&tickslock);
  return 0;
}

uint64
sys_kill(void)
{
  int pid;

  argint(0, &pid);
  return kkill(pid);
}

// return how many clock tick interrupts have occurred
// since start.
uint64
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}

uint64
sys_sem_create(void)
{
  int initial_value;

  argint(0, &initial_value);
  return ksem_create(initial_value);
}

uint64
sys_sem_wait(void)
{
  int id;

  argint(0, &id);
  return ksem_wait(id);
}

uint64
sys_sem_signal(void)
{
  int id;

  argint(0, &id);
  return ksem_signal(id);
}

uint64
sys_clone(void)
{
  uint64 fn, arg, stack;

  argaddr(0, &fn);
  argaddr(1, &arg);
  argaddr(2, &stack);

  return kclone(fn, arg, stack);
}

uint64
sys_join(void)
{
  return kjoin();
}

uint64
sys_thread_exit(void)
{
  return kthread_exit();
}