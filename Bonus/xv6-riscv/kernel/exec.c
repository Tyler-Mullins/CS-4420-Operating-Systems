#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"
#include "elf.h"

static int loadseg(pde_t *, uint64, struct inode *, uint, uint);

// map ELF permissions to PTE permission bits.
int
flags2perm(int flags)
{
  int perm = 0;
  if (flags & 0x1)
    perm = PTE_X;
  if (flags & 0x2)
    perm |= PTE_W;
  return perm;
}

//
// the implementation of the exec() system call
//
int
kexec(char *path, char **argv)
{
  char *s, *last;
  int i, off;
  uint64 argc, sz = 0, sp, ustack[MAXARG], stackbase;
  struct elfhdr elf;
  struct inode *ip;
  struct proghdr ph;
  pagetable_t pagetable = 0;
  struct vmspace *oldvm, *newvm = 0;
  struct proc *p = myproc();

  oldvm = p->vmspace;

  // For now, exec is only supported when this is the
  // only process/thread using the address space.
  acquire(&oldvm->lock);

  if (oldvm->refcount != 1 || oldvm->execing) {
    release(&oldvm->lock);
    return -1;
  }

  oldvm->execing = 1;

  release(&oldvm->lock);

  begin_op();

  // Open the executable file.
  if ((ip = namei(path)) == 0)
    goto bad;
  ilock(ip);

  // Read the ELF header.
  if (readi(ip, 0, (uint64)&elf, 0, sizeof(elf)) != sizeof(elf))
    goto bad;

  // Is this really an ELF file?
  if (elf.magic != ELF_MAGIC)
    goto bad;

  if ((pagetable = proc_pagetable(p)) == 0)
    goto bad;

  // Load program into memory.
  for (i = 0, off = elf.phoff; i < elf.phnum; i++, off += sizeof(ph)) {
    if (readi(ip, 0, (uint64)&ph, off, sizeof(ph)) != sizeof(ph))
      goto bad;
    if (ph.type != ELF_PROG_LOAD)
      continue;
    if (ph.memsz < ph.filesz)
      goto bad;
    if (ph.vaddr + ph.memsz < ph.vaddr)
      goto bad;
    if (ph.vaddr % PGSIZE != 0)
      goto bad;

    uint64 sz1;
    if ((sz1 = uvmalloc(pagetable, sz, ph.vaddr + ph.memsz,
                        flags2perm(ph.flags))) == 0)
      goto bad;

    sz = sz1;

    if (loadseg(pagetable, ph.vaddr, ip, ph.off, ph.filesz) < 0)
      goto bad;
  }

  iunlockput(ip);
  end_op();
  ip = 0;

  // Allocate stack and guard page.
  sz = PGROUNDUP(sz);

  uint64 sz1;
  if ((sz1 = uvmalloc(pagetable, sz,
                      sz + (USERSTACK + 1) * PGSIZE, PTE_W)) == 0)
    goto bad;

  sz = sz1;
  uvmclear(pagetable, sz - (USERSTACK + 1) * PGSIZE);

  sp = sz;
  stackbase = sp - USERSTACK * PGSIZE;

  // Copy argument strings into the new stack.
  for (argc = 0; argv[argc]; argc++) {
    if (argc >= MAXARG)
      goto bad;

    sp -= strlen(argv[argc]) + 1;
    sp -= sp % 16;

    if (sp < stackbase)
      goto bad;

    if (copyout(pagetable, sz, sp, argv[argc],
                strlen(argv[argc]) + 1) < 0)
      goto bad;

    ustack[argc] = sp;
  }

  ustack[argc] = 0;

  // Copy the argv pointer array.
  sp -= (argc + 1) * sizeof(uint64);
  sp -= sp % 16;

  if (sp < stackbase)
    goto bad;

  if (copyout(pagetable, sz, sp, (char *)ustack,
              (argc + 1) * sizeof(uint64)) < 0)
    goto bad;

  // Allocate the new shared address-space structure.
  newvm = (struct vmspace *)kalloc();
  if (newvm == 0)
    goto bad;

  memset(newvm, 0, sizeof(*newvm));
  initlock(&newvm->lock, "vmspace");
  newvm->pagetable = pagetable;
  newvm->sz = sz;
  newvm->refcount = 1;

  // Set up the arguments for user main(argc, argv).
  p->trapframe->a1 = sp;

  // Save program name for debugging.
  for (last = s = path; *s; s++)
    if (*s == '/')
      last = s + 1;

  safestrcpy(p->name, last, sizeof(p->name));

  // Commit to the new address space.
  acquire(&oldvm->lock);

  // Remove this thread's trapframe mapping from the old page table.
  uvmunmap(oldvm->pagetable, p->trapframe_va, 1, 0);

  // Save the old address-space information.
  pagetable_t oldpagetable = oldvm->pagetable;
  uint64 oldsz = oldvm->sz;

  // The old address space is no longer in use.
  oldvm->refcount = 0;

  release(&oldvm->lock);

  // Switch this thread to the new address space.
  p->vmspace = newvm;
  pagetable = 0;
  newvm = 0;

  // Destroy the old address space.
  proc_freepagetable(oldpagetable, oldsz);
  kfree((void *)oldvm);

  p->trapframe->epc = elf.entry;
  p->trapframe->sp = sp;

  return argc;

bad:

  acquire(&oldvm->lock);
  oldvm->execing = 0;
  release(&oldvm->lock);

  if (pagetable) {
    // Remove the new page table's trapframe mapping.
    uvmunmap(pagetable, p->trapframe_va, 1, 0);
    proc_freepagetable(pagetable, sz);
  }

  if (newvm)
    kfree((void *)newvm);

  if (ip) {
    iunlockput(ip);
    end_op();
  }

  return -1;
}

// Load an ELF program segment into pagetable at virtual address va.
// va must be page-aligned
// and the pages from va to va+sz must already be mapped.
// Returns 0 on success, -1 on failure.
static int
loadseg(pagetable_t pagetable, uint64 va, struct inode *ip, uint offset,
        uint sz)
{
  uint i, n;
  uint64 pa;

  for (i = 0; i < sz; i += PGSIZE) {
    pa = walkaddr(pagetable, va + i);
    if (pa == 0)
      panic("loadseg: address should exist");
    if (sz - i < PGSIZE)
      n = sz - i;
    else
      n = PGSIZE;
    if (readi(ip, 0, (uint64)pa, offset + i, n) != n)
      return -1;
  }

  return 0;
}
