#include <proc.h>
#include <kmalloc.h>
#include <string.h>
#include <sync.h>
#include <pmm.h>
#include <error.h>
#include <sched.h>
#include <elf.h>
#include <vmm.h>
#include <trap.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <unistd.h>
#include <riscv.h>

/* ------------- process/thread mechanism design&implementation -------------
(an simplified Linux process/thread mechanism )
introduction:
  ucore implements a simple process/thread mechanism. process contains the independent memory sapce, at least one threads
for execution, the kernel data(for management), processor state (for context switch), files(in lab6), etc. ucore needs to
manage all these details efficiently. In ucore, a thread is just a special kind of process(share process's memory).
------------------------------
process state       :     meaning               -- reason
    PROC_UNINIT     :   uninitialized           -- alloc_proc
    PROC_SLEEPING   :   sleeping                -- try_free_pages, do_wait, do_sleep
    PROC_RUNNABLE   :   runnable(maybe running) -- proc_init, wakeup_proc,
    PROC_ZOMBIE     :   almost dead             -- do_exit

-----------------------------
process state changing:

  alloc_proc                                 RUNNING
      +                                   +--<----<--+
      +                                   + proc_run +
      V                                   +-->---->--+
PROC_UNINIT -- proc_init/wakeup_proc --> PROC_RUNNABLE -- try_free_pages/do_wait/do_sleep --> PROC_SLEEPING --
                                           A      +                                                           +
                                           |      +--- do_exit --> PROC_ZOMBIE                                +
                                           +                                                                  +
                                           -----------------------wakeup_proc----------------------------------
-----------------------------
process relations
parent:           proc->parent  (proc is children)
children:         proc->cptr    (proc is parent)
older sibling:    proc->optr    (proc is younger sibling)
younger sibling:  proc->yptr    (proc is older sibling)
-----------------------------
related syscall for process:
SYS_exit        : process exit,                           -->do_exit
SYS_fork        : create child process, dup mm            -->do_fork-->wakeup_proc
SYS_wait        : wait process                            -->do_wait
SYS_exec        : after fork, process execute a program   -->load a program and refresh the mm
SYS_clone       : create child thread                     -->do_fork-->wakeup_proc
SYS_yield       : process flag itself need resecheduling, -- proc->need_sched=1, then scheduler will rescheule this process
SYS_sleep       : process sleep                           -->do_sleep
SYS_kill        : kill process                            -->do_kill-->proc->flags |= PF_EXITING
                                                                 -->wakeup_proc-->do_wait-->do_exit
SYS_getpid      : get the process's pid

*/

// the process set's list
list_entry_t proc_list;

#define HASH_SHIFT 10
#define HASH_LIST_SIZE (1 << HASH_SHIFT)
#define pid_hashfn(x) (hash32(x, HASH_SHIFT))

// has list for process set based on pid
static list_entry_t hash_list[HASH_LIST_SIZE];

// idle proc
struct proc_struct *idleproc = NULL;
// init proc
struct proc_struct *initproc = NULL;
// current proc
struct proc_struct *current = NULL;

static int nr_process = 0;

void kernel_thread_entry(void);
void forkrets(struct trapframe *tf);
void switch_to(struct context *from, struct context *to);

//lab4 请补充你在lab4中的代码

//LAB4 function2 2512832
static struct proc_struct *
alloc_proc(void)
{
    struct proc_struct *proc = kmalloc(sizeof(struct proc_struct));
    if (proc != NULL)
    {
        /* Clear context, pointers, flags and name before exposing the PCB. */
        memset(proc, 0, sizeof(*proc));
        proc->state = PROC_UNINIT;
        proc->pid = -1;
        proc->pgdir = boot_pgdir_pa;
        list_init(&proc->list_link);
        list_init(&proc->hash_link);
    }
    return proc;
}


//LAB4 function3  2512973

//进入调度器，选择下一个可运行线程。如果选中其他线程，空闲执行流会暂停在这个调用链中；
// 以后重新获得 CPU 时，继续完成调用并回到循环。


// set_proc_name - set the name of proc
char *
set_proc_name(struct proc_struct *proc, const char *name)
{
    memset(proc->name, 0, sizeof(proc->name));
    return memcpy(proc->name, name, PROC_NAME_LEN);
}

// get_proc_name - get the name of proc
char *
get_proc_name(struct proc_struct *proc)
{
    static char name[PROC_NAME_LEN + 1];
    memset(name, 0, sizeof(name));
    return memcpy(name, proc->name, PROC_NAME_LEN);
}

// set_links - set the relation links of process
static void
set_links(struct proc_struct *proc)
{
    list_add(&proc_list, &(proc->list_link));
    proc->yptr = NULL;
    if ((proc->optr = proc->parent->cptr) != NULL)
    {
        proc->optr->yptr = proc;
    }
    proc->parent->cptr = proc;
    nr_process++;
}

// remove_links - clean the relation links of process
static void
remove_links(struct proc_struct *proc)
{
    list_del(&(proc->list_link));
    if (proc->optr != NULL)
    {
        proc->optr->yptr = proc->yptr;
    }
    if (proc->yptr != NULL)
    {
        proc->yptr->optr = proc->optr;
    }
    else
    {
        proc->parent->cptr = proc->optr;
    }
    nr_process--;
}

// get_pid - alloc a unique pid for process
static int
get_pid(void)
{
    static_assert(MAX_PID > MAX_PROCESS);
    struct proc_struct *proc;
    list_entry_t *list = &proc_list, *le;
    static int next_safe = MAX_PID, last_pid = MAX_PID;
    if (++last_pid >= MAX_PID)
    {
        last_pid = 1;
        goto inside;
    }
    if (last_pid >= next_safe)
    {
    inside:
        next_safe = MAX_PID;
    repeat:
        le = list;
        while ((le = list_next(le)) != list)
        {
            proc = le2proc(le, list_link);
            if (proc->pid == last_pid)
            {
                if (++last_pid >= next_safe)
                {
                    if (last_pid >= MAX_PID)
                    {
                        last_pid = 1;
                    }
                    next_safe = MAX_PID;
                    goto repeat;
                }
            }
            else if (proc->pid > last_pid && next_safe > proc->pid)
            {
                next_safe = proc->pid;
            }
        }
    }
    return last_pid;
}


// forkret -- the first kernel entry point of a new thread/process
// NOTE: the addr of forkret is setted in copy_thread function
//       after switch_to, the current proc will execute here.
static void
forkret(void)
{
    forkrets(current->tf);
}

// hash_proc - add proc into proc hash_list
static void
hash_proc(struct proc_struct *proc)
{
    list_add(hash_list + pid_hashfn(proc->pid), &(proc->hash_link));
}

// unhash_proc - delete proc from proc hash_list
static void
unhash_proc(struct proc_struct *proc)
{
    list_del(&(proc->hash_link));
}

// find_proc - find proc frome proc hash_list according to pid
struct proc_struct *
find_proc(int pid)
{
    if (0 < pid && pid < MAX_PID)
    {
        list_entry_t *list = hash_list + pid_hashfn(pid), *le = list;
        while ((le = list_next(le)) != list)
        {
            struct proc_struct *proc = le2proc(le, hash_link);
            if (proc->pid == pid)
            {
                return proc;
            }
        }
    }
    return NULL;
}

//lab5 function2 2513803 update kernel_thread
int
kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags)
{
    struct trapframe tf;
    memset(&tf, 0, sizeof(tf));
    tf.gpr.s0 = (uintptr_t)fn;
    tf.gpr.s1 = (uintptr_t)arg;
    tf.status = (read_csr(sstatus) | SSTATUS_SPP | SSTATUS_SPIE) & ~SSTATUS_SIE;
    tf.epc = (uintptr_t)kernel_thread_entry;
    return do_fork(clone_flags | CLONE_VM, 0, &tf);
}


// setup_kstack - alloc pages with size KSTACKPAGE as process kernel stack
static int
setup_kstack(struct proc_struct *proc)
{
    struct Page *page = alloc_pages(KSTACKPAGE);
    if (page != NULL)
    {
        proc->kstack = (uintptr_t)page2kva(page);
        return 0;
    }
    return -E_NO_MEM;
}

// put_kstack - free the memory space of process kernel stack
static void
put_kstack(struct proc_struct *proc)
{
    free_pages(kva2page((void *)(proc->kstack)), KSTACKPAGE);
}

// setup_pgdir - alloc one page as PDT
static int
setup_pgdir(struct mm_struct *mm)
{
    struct Page *page;
    if ((page = alloc_page()) == NULL)
    {
        return -E_NO_MEM;
    }
    pde_t *pgdir = page2kva(page);
    memcpy(pgdir, boot_pgdir_va, PGSIZE);

    mm->pgdir = pgdir;
    return 0;
}

// put_pgdir - free the memory space of PDT
static void
put_pgdir(struct mm_struct *mm)
{
    free_page(kva2page(mm->pgdir));
}


// setup_kstack - alloc pages with size KSTACKPAGE as process kernel stack


// put_kstack - free the memory space of process kernel stack


// setup_pgdir - alloc one page as PDT


// put_pgdir - free the memory space of PDT


//lab5 function3 2512973 update copy_mm
static void
copy_thread(struct proc_struct *proc, uintptr_t stack, struct trapframe *tf)
{
    static_assert(sizeof(struct trapframe) <= KSTACKSIZE);
    assert(proc->kstack != 0 && tf != NULL);
    proc->tf = (struct trapframe *)(proc->kstack + KSTACKSIZE - sizeof(*tf));
    memcpy(proc->tf, tf, sizeof(*tf));
    proc->tf->gpr.a0 = 0;
    proc->tf->gpr.sp = stack != 0 ? stack : (uintptr_t)proc->tf;
    proc->context.ra = (uintptr_t)forkret;
    proc->context.sp = (uintptr_t)proc->tf;
}

/* Discard only an unpublished, privately owned fork address space.
 * Reclaim complete empty user tables: exit_range's partial-range walk is not
 * safe for rollback when several VMAs occupy the same upper-level table.
 */
static void
 discard_fork_mm(struct mm_struct *mm)
{
    assert(mm_count(mm) == 0);
    if (mm->pgdir != NULL)
    {
        list_entry_t *le = &mm->mmap_list;
        while ((le = list_next(le)) != &mm->mmap_list)
        {
            struct vma_struct *vma = le2vma(le, list_link);
            unmap_range(mm->pgdir, vma->vm_start, vma->vm_end);
        }
        for (size_t i = PDX1(USERBASE); i <= PDX1(USERTOP - 1); i++)
        {
            pde_t entry = mm->pgdir[i];
            if (!(entry & PTE_V) || entry == boot_pgdir_va[i])
            {
                continue;
            }
            assert(!(entry & (PTE_R | PTE_W | PTE_X)));
            pde_t *pd0 = page2kva(pde2page(entry));
            for (size_t j = 0; j < NPDEENTRY; j++)
            {
                if (pd0[j] & PTE_V)
                {
                    assert(!(pd0[j] & (PTE_R | PTE_W | PTE_X)));
                    pte_t *pt = page2kva(pde2page(pd0[j]));
                    for (size_t k = 0; k < NPTEENTRY; k++)
                    {
                        assert(!(pt[k] & PTE_V));
                    }
                    free_page(pde2page(pd0[j]));
                    pd0[j] = 0;
                }
            }
            free_page(pde2page(entry));
            mm->pgdir[i] = 0;
        }
        put_pgdir(mm);
    }
    mm_destroy(mm);
}

static int
copy_mm(uint32_t clone_flags, struct proc_struct *proc)
{
    struct mm_struct *oldmm = current->mm, *mm;
    int ret;
    proc->mm = NULL;
    proc->pgdir = boot_pgdir_pa;
    if (oldmm == NULL)
    {
        return 0;
    }
    if (clone_flags & CLONE_VM)
    {
        mm = oldmm;
    }
    else
    {
        if ((mm = mm_create()) == NULL)
        {
            return -E_NO_MEM;
        }
        if ((ret = setup_pgdir(mm)) != 0)
        {
            mm_destroy(mm);
            return ret;
        }
        lock_mm(oldmm);
        ret = dup_mmap(mm, oldmm);
        unlock_mm(oldmm);
        if (ret != 0)
        {
            discard_fork_mm(mm);
            return ret;
        }
    }
    bool intr_flag;
    local_intr_save(intr_flag);
    mm_count_inc(mm);
    local_intr_restore(intr_flag);
    proc->mm = mm;
    proc->pgdir = PADDR(mm->pgdir);
    return 0;
}




//lab5 function2 2513803
// binary is an embedded kernel ELF image, not an arbitrary user pointer.
static int
load_icode(unsigned char *binary, size_t size)
{
    struct elfhdr elf;
    struct proghdr ph;
    struct mm_struct *mm = NULL;
    int ret = -E_INVAL_ELF;
    bool entry_ok = 0;
    if (current->mm != NULL || binary == NULL || size < sizeof(elf)) {
        return -E_INVAL_ELF;
    }
    memcpy(&elf, binary, sizeof(elf));
    if (elf.e_magic != ELF_MAGIC || elf.e_elf[0] != 2 ||
        elf.e_elf[1] != 1 || elf.e_elf[2] != 1 ||
        elf.e_type != 2 || elf.e_machine != 243 || elf.e_version != 1 ||
        elf.e_ehsize != sizeof(elf) || elf.e_phentsize != sizeof(ph) ||
        elf.e_phnum == 0 || elf.e_phoff > size ||
        elf.e_phnum > (size - elf.e_phoff) / sizeof(ph)) {
        return ret;
    }
    // Validate every segment before allocating or copying anything.
    for (size_t i = 0; i < elf.e_phnum; i++) {
        memcpy(&ph, binary + elf.e_phoff + i * sizeof(ph), sizeof(ph));
        if (ph.p_type != ELF_PT_LOAD) continue;
        if (ph.p_filesz > ph.p_memsz || ph.p_offset > size ||
            ph.p_filesz > size - ph.p_offset ||
            (ph.p_align > 1 && ((ph.p_align & (ph.p_align - 1)) != 0 ||
             ((ph.p_va - ph.p_offset) & (ph.p_align - 1)) != 0))) return ret;
        if (ph.p_memsz == 0) continue;
        if (ph.p_va < USERBASE || ph.p_va >= USTACKTOP - USTACKSIZE ||
            ph.p_memsz > USTACKTOP - USTACKSIZE - ph.p_va ||
            !(ph.p_flags & (ELF_PF_R | ELF_PF_W | ELF_PF_X)) ||
            ((ph.p_flags & ELF_PF_W) && !(ph.p_flags & ELF_PF_R))) return ret;
        // Reject page-overlapping LOADs: mm_map cannot safely merge them.
        for (size_t j = 0; j < i; j++) {
            struct proghdr prev;
            memcpy(&prev, binary + elf.e_phoff + j * sizeof(prev), sizeof(prev));
            if (prev.p_type == ELF_PT_LOAD && prev.p_memsz != 0 &&
                ROUNDDOWN(ph.p_va, PGSIZE) < ROUNDUP(prev.p_va + prev.p_memsz, PGSIZE) &&
                ROUNDDOWN(prev.p_va, PGSIZE) < ROUNDUP(ph.p_va + ph.p_memsz, PGSIZE)) return ret;
        }
        if ((ph.p_flags & ELF_PF_X) && elf.e_entry >= ph.p_va &&
            elf.e_entry < ph.p_va + ph.p_memsz) entry_ok = 1;
    }
    if (!entry_ok || (elf.e_entry & 1)) return ret;
    ret = -E_NO_MEM;
    if ((mm = mm_create()) == NULL) return ret;
    if (setup_pgdir(mm) != 0) goto bad_mm;
    for (size_t i = 0; i < elf.e_phnum; i++) {
        memcpy(&ph, binary + elf.e_phoff + i * sizeof(ph), sizeof(ph));
        if (ph.p_type != ELF_PT_LOAD || ph.p_memsz == 0) continue;
        uint32_t vm_flags = 0, perm = PTE_U | PTE_A;
        if (ph.p_flags & ELF_PF_R) { vm_flags |= VM_READ; perm |= PTE_R; }
        if (ph.p_flags & ELF_PF_W) { vm_flags |= VM_WRITE; perm |= PTE_W | PTE_D; }
        if (ph.p_flags & ELF_PF_X) { vm_flags |= VM_EXEC; perm |= PTE_X; }
        if ((ret = mm_map(mm, ph.p_va, ph.p_memsz, vm_flags, NULL)) != 0) goto bad_pgdir;
        for (uintptr_t va = ROUNDDOWN(ph.p_va, PGSIZE);
             va < ph.p_va + ph.p_memsz; va += PGSIZE) {
            struct Page *page = pgdir_alloc_page(mm->pgdir, va, perm);
            if (page == NULL) { ret = -E_NO_MEM; goto bad_pgdir; }
            void *kva = page2kva(page);
            memset(kva, 0, PGSIZE);
            uintptr_t lo = (va < ph.p_va) ? ph.p_va : va;
            uintptr_t hi = va + PGSIZE;
            if (hi > ph.p_va + ph.p_filesz) hi = ph.p_va + ph.p_filesz;
            if (lo < hi) memcpy((char *)kva + lo - va,
                               binary + ph.p_offset + lo - ph.p_va, hi - lo);
        }
    }
    if ((ret = mm_map(mm, USTACKTOP - USTACKSIZE, USTACKSIZE,
                      VM_READ | VM_WRITE | VM_STACK, NULL)) != 0) goto bad_pgdir;
    // No demand-paging dependency: eagerly allocate the stack except its guard page.
    for (uintptr_t va = USTACKTOP - USTACKSIZE + PGSIZE; va < USTACKTOP; va += PGSIZE) {
        struct Page *page = pgdir_alloc_page(mm->pgdir, va, PTE_U | PTE_R | PTE_W | PTE_A | PTE_D);
        if (page == NULL) { ret = -E_NO_MEM; goto bad_pgdir; }
        memset(page2kva(page), 0, PGSIZE);
    }
    mm_count_inc(mm);
    current->mm = mm;
    current->pgdir = PADDR(mm->pgdir);
    lsatp(current->pgdir);
    flush_tlb();
    asm volatile("fence.i" ::: "memory");
    struct trapframe *tf = current->tf;
    uintptr_t status = tf->status;
    memset(tf, 0, sizeof(*tf));
    tf->gpr.sp = USTACKTOP;
    tf->epc = elf.e_entry;
    tf->status = (status | SSTATUS_SPIE) & ~(SSTATUS_SPP | SSTATUS_SIE);
    return 0;

bad_pgdir:
    exit_mmap(mm);
    put_pgdir(mm);
bad_mm:
    mm_destroy(mm);
    return ret;
}

int//替换当前进程的程序映像，准备新程序和现场
do_execve(const char *name, size_t len, unsigned char *binary, size_t size)
{
    struct mm_struct *mm = current->mm;
    char local_name[PROC_NAME_LEN + 1];
    memset(local_name, 0, sizeof(local_name));//复制程序名，检测二进制地址是否合法
    if (len > PROC_NAME_LEN) len = PROC_NAME_LEN;
    lock_mm(mm);
    bool valid = len == 0 || copy_from_user(mm, local_name, name, len, 0);
    unlock_mm(mm);
    if (!valid) return -E_INVAL;
    // exec's binary argument is a kernel-embedded image in this lab ABI.
    // Reject user-backed buffers before tearing down the old address space.
    uintptr_t start = (uintptr_t)binary;
    if (size == 0 || start + size < start || !KERN_ACCESS(start, start + size)) return -E_INVAL;
    if (mm != NULL) {
        lsatp(boot_pgdir_pa);
        flush_tlb();
        current->mm = NULL;
        current->pgdir = boot_pgdir_pa;////切换到内核页表，解除旧用户地址空间
        if (mm_count_dec(mm) == 0) {
            exit_mmap(mm);
            put_pgdir(mm);
            mm_destroy(mm);
        }
    }
    int ret = load_icode(binary, size);//
    if (ret != 0) {
        do_exit(ret);//加载失败则调用 do_exit()
        return ret; // do_exit must not return in the integrated kernel.
    }
    set_proc_name(current, local_name);//更新进程名并返回
    return 0;
}

int
do_wait(int pid, int *code_store)
{
    struct mm_struct *mm = current->mm;
    if (code_store != NULL && !user_mem_check(mm, (uintptr_t)code_store, sizeof(int), 1)) return -E_INVAL;
    for (;;) {
        bool intr_flag, has_child = 0;
        struct proc_struct *proc = NULL;
        local_intr_save(intr_flag);
        if (pid > 0) {
            proc = find_proc(pid);
            if (proc != NULL && proc->parent == current) has_child = 1;
            else proc = NULL;
            if (proc != NULL && proc->state != PROC_ZOMBIE) proc = NULL;
        } else if (pid == 0) {
            for (struct proc_struct *p = current->cptr; p != NULL; p = p->optr) {
                has_child = 1;
                if (p->state == PROC_ZOMBIE) { proc = p; break; }
            }
        }
        if (proc != NULL) {
            int code = proc->exit_code;
            if (code_store != NULL && !copy_to_user(mm, code_store, &code, sizeof(code))) {
                local_intr_restore(intr_flag);
                return -E_INVAL;
            }
            unhash_proc(proc);
            remove_links(proc);
            local_intr_restore(intr_flag);
            put_kstack(proc);
            kfree(proc);
            return 0;
        }
        if (!has_child) {
            local_intr_restore(intr_flag);
            return -E_BAD_PROC;
        }
        current->state = PROC_SLEEPING;
        current->wait_state = WT_CHILD;
        local_intr_restore(intr_flag);
        schedule();
        if (current->flags & PF_EXITING) {
            do_exit(-E_KILLED);
            return -E_KILLED;
        }
    }
}

static int//从内核线程启动用户程序的入口
kernel_execve(const char *name, unsigned char *binary, size_t size)
{
    // S-mode ecall belongs to SBI/OpenSBI, not our user syscall dispatcher.
    // Use a synthetic trapframe and the common forkrets -> __trapret -> sret path.
    struct trapframe tf;
    struct trapframe *old_tf = current->tf;
    memset(&tf, 0, sizeof(tf));
    tf.status = read_csr(sstatus);
    current->tf = &tf;
    int ret = do_execve(name, strlen(name), binary, size);
    if (ret != 0) {
        current->tf = old_tf;
        return ret;
    }
    bool intr_flag;
    local_intr_save(intr_flag);
    forkrets(&tf);
    panic("kernel_execve: forkrets returned");
}



//lab5 function3 2512973
int
do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf)//clone_flags：控制是否共享地址空间等创建行为
{
    assert(current != NULL && tf != NULL);
    if (nr_process >= MAX_PROCESS)
    {
        return -E_NO_FREE_PROC;//进程数量已达到上限，直接返回“没有可用进程名额”。
    }
    int ret = -E_NO_MEM;//默认错误码
    struct proc_struct *proc = alloc_proc();//分配并初始化子进程的 PCB
    if (proc == NULL)
    {
        return ret;
    }
    if ((ret = setup_kstack(proc)) != 0)//为子进程分配内核栈
    {
        goto bad_proc;
    }
    if ((ret = copy_mm(clone_flags, proc)) != 0)//复制或共享父进程的地址空间
    {
        goto bad_stack;
    }
    proc->parent = current;//将当前进程设置为子进程的父进程
    copy_thread(proc, stack, tf);//设置子进程的陷阱帧和调度上下文

    bool intr_flag;
    local_intr_save(intr_flag);//保存当前中断状态并关闭本地中断
    if (nr_process >= MAX_PROCESS)//检查进程数量
    {
        local_intr_restore(intr_flag);
        ret = -E_NO_FREE_PROC;
        goto bad_mm;
    }
    proc->pid = get_pid();
    hash_proc(proc);
    set_links(proc);
    wakeup_proc(proc);
    int pid = proc->pid;
    local_intr_restore(intr_flag);
    return pid;

bad_mm:
    if (proc->mm != NULL)
    {
        struct mm_struct *mm = proc->mm;
        local_intr_save(intr_flag);
        bool last = (mm_count_dec(mm) == 0);
        local_intr_restore(intr_flag);
        proc->mm = NULL;
        proc->pgdir = boot_pgdir_pa;
        if (last)
        {
            discard_fork_mm(mm);
        }
    }
bad_stack:
    put_kstack(proc);
bad_proc:
    kfree(proc);
    return ret;
}


//lab5 function4 2512973
int//不立即释放PCB/内核栈，退出进程此时仍在使用自己的内核栈，后续 schedule 和 switch_to 还需要访问 current 及其 context。
do_exit(int error_code)
{
    assert(current != NULL);
    if (current == idleproc || current == initproc)
    {
        panic("idleproc and initproc must not exit.\n");
    }
    assert(current->parent != NULL && initproc != NULL);

    struct proc_struct *dying = current;
    struct mm_struct *mm = dying->mm;
    bool intr_flag, last_mm = 0;
    local_intr_save(intr_flag);
    dying->flags |= PF_EXITING;
    if (mm != NULL)
    {
        /* Leave the user root before its final reference can be released. */
        asm volatile("" ::: "memory");
        write_csr(satp, ((uintptr_t)SATP_MODE_SV39 << 60) |
                        (boot_pgdir_pa >> RISCV_PGSHIFT));
        flush_tlb();
        asm volatile("" ::: "memory");
        dying->pgdir = boot_pgdir_pa;
        dying->mm = NULL;
        assert(mm_count(mm) > 0);
        last_mm = (mm_count_dec(mm) == 0);
    }
    local_intr_restore(intr_flag);
    if (last_mm)
    {
        /* This detached zero-reference mm has the same ownership as a failed
         * private fork. Reuse its complete cleanup instead of exit_range's
         * unsafe partial-table reclamation; no live sharer is affected.
         */
        discard_fork_mm(mm);
    }

    local_intr_save(intr_flag);
    dying->exit_code = error_code;
    dying->wait_state = 0;
    dying->state = PROC_ZOMBIE;

    bool adopted_zombie = 0;
    while (dying->cptr != NULL)
    {
        struct proc_struct *child = dying->cptr;
        dying->cptr = child->optr;
        if (dying->cptr != NULL)
        {
            dying->cptr->yptr = NULL;
        }
        child->parent = initproc;
        child->yptr = NULL;
        child->optr = initproc->cptr;
        if (child->optr != NULL)
        {
            child->optr->yptr = child;
        }
        initproc->cptr = child;
        if (child->state == PROC_ZOMBIE)
        {
            adopted_zombie = 1;
        }
    }
    struct proc_struct *parent = dying->parent;
    if (parent->state == PROC_SLEEPING && parent->wait_state == WT_CHILD)
    {
        wakeup_proc(parent);
    }
    if (adopted_zombie && initproc->state == PROC_SLEEPING &&
        initproc->wait_state == WT_CHILD)
    {
        wakeup_proc(initproc);
    }
    /* Keep the zombie publication atomic through the handoff. Its PCB, stack
     * and list/hash entries remain available for do_wait to reap later.
     */
    schedule();
    local_intr_restore(intr_flag);
    panic("a zombie process resumed after do_exit.\n");
}

int
do_yield(void)
{
    current->need_resched = 1;
    return 0;
}

int
do_kill(int pid)
{
    int ret = -E_BAD_PROC;
    bool intr_flag;
    local_intr_save(intr_flag);
    if (pid <= 0 || pid >= MAX_PID)
    {
        ret = -E_INVAL;
    }
    else
    {
        struct proc_struct *proc = find_proc(pid);
        if (proc != NULL)
        {
            if (proc == idleproc || proc == initproc ||
                proc->state == PROC_ZOMBIE || (proc->flags & PF_EXITING))
            {
                ret = -E_INVAL;
            }
            else
            {
                proc->flags |= PF_EXITING;
                if (proc->state == PROC_SLEEPING &&
                    (proc->wait_state & WT_INTERRUPTED))
                {
                    wakeup_proc(proc);
                }
                ret = 0;
            }
        }
    }
    local_intr_restore(intr_flag);
    return ret;
}


#define __KERNEL_EXECVE(name, binary, size) ({           \
    cprintf("kernel_execve: pid = %d, name = \"%s\".\n", \
            current->pid, name);                         \
    kernel_execve(name, binary, (size_t)(size));         \
})

#define KERNEL_EXECVE(x) ({                                    \
    extern unsigned char _binary_obj___user_##x##_out_start[], \
        _binary_obj___user_##x##_out_size[];                   \
    __KERNEL_EXECVE(#x, _binary_obj___user_##x##_out_start,    \
                    _binary_obj___user_##x##_out_size);        \
})

#define __KERNEL_EXECVE2(x, xstart, xsize) ({   \
    extern unsigned char xstart[], xsize[];     \
    __KERNEL_EXECVE(#x, xstart, (size_t)xsize); \
})

#define KERNEL_EXECVE2(x, xstart, xsize) __KERNEL_EXECVE2(x, xstart, xsize)


//lab5 function2 2513803
static int
user_main(void *arg)
{
#ifdef TEST
    KERNEL_EXECVE2(TEST, TESTSTART, TESTSIZE);
#else
    KERNEL_EXECVE(hello);
#endif
    panic("user_main: exec failed");
}
//内核通过 `proc_init` 创建 init 线程，再由 `init_main` 创建执行 `user_main` 的线程，
// 随后通过 `kernel_execve → do_execve → load_icode` 加载 ELF 程序、建立用户地址空间和用户栈、设置陷阱帧，
// 最后经 `forkrets → __trapret → sret` 切换到用户态，从程序入口开始执行。
static int
init_main(void *arg)
{
    kmalloc_reclaim();
    size_t free_before = nr_free_pages();
    int pid = kernel_thread(user_main, NULL, 0);
    if (pid <= 0) panic("init_main: cannot create user_main (%d)", pid);
    while (do_wait(0, NULL) == 0) schedule();
    cprintf("all user-mode processes have quit.\n");

    kmalloc_reclaim();
    size_t free_after = nr_free_pages();
    if (free_after != free_before) {
        cprintf("init memory check: before %lu pages, after %lu pages\n",
                free_before, free_after);
    }
    assert(free_before == free_after);
    assert(current == initproc && nr_process == 2);
    assert(initproc->cptr == NULL && initproc->mm == NULL);
    assert(list_next(&proc_list) == &initproc->list_link);
    assert(list_next(&initproc->list_link) == &proc_list);
    cprintf("init check memory pass.\n");
    // init is the permanent adopter of orphan processes and must not do_exit.
    for (;;) {
        do_wait(0, NULL);
        schedule();
    }
}



/* Restore the Lab 4 execution and initialization interfaces. */
void
proc_init(void)
{
    list_init(&proc_list);
    for (int i = 0; i < HASH_LIST_SIZE; i++)
    {
        list_init(&hash_list[i]);
    }

    idleproc = alloc_proc();
    assert(idleproc != NULL);
    idleproc->pid = 0;
    idleproc->state = PROC_RUNNABLE;
    idleproc->kstack = (uintptr_t)bootstack;
    idleproc->pgdir = boot_pgdir_pa;
    idleproc->need_resched = 1;
    /* set_proc_name copies PROC_NAME_LEN bytes, so use padded names. */
    const char idle_name[PROC_NAME_LEN + 1] = "idle";
    set_proc_name(idleproc, idle_name);
    current = idleproc;
    nr_process++;

    int pid = kernel_thread(init_main, "Hello world!!", 0);
    assert(pid > 0);
    initproc = find_proc(pid);
    assert(initproc != NULL && initproc->pid == 1);
    const char init_name[PROC_NAME_LEN + 1] = "init";
    set_proc_name(initproc, init_name);
    assert(current == idleproc && idleproc->pid == 0);
    assert(initproc->parent == idleproc && initproc->state == PROC_RUNNABLE);
    assert(initproc->mm == NULL && initproc->pgdir == boot_pgdir_pa);
    assert(nr_process == 2);
}

void
cpu_idle(void)   //空闲线程的执行主体，不正常返回
{
    while (1)
    {
        if (current->need_resched)
        {
            schedule();
        }
    }
}

void
proc_run(struct proc_struct *proc)
{
    if (proc != current)
    {
        bool intr_flag;   //在current栈上保存中断状态
        local_intr_save(intr_flag);//记录原中断使能状态，并关闭中断
        {
            struct proc_struct *prev = current;
            current = proc;

            /* Order current and page-table memory before installing satp. */
            asm volatile("" ::: "memory");//编译器内存屏障
            write_csr(satp, ((uintptr_t)SATP_MODE_SV39 << 60) |
                            (proc->pgdir >> RISCV_PGSHIFT));  //将页表切换到新进程的页表。
            flush_tlb();//执行实际的 RISC-V 地址转换同步指令
            asm volatile("" ::: "memory");
            switch_to(&prev->context, &proc->context); //进行实际的寄存器上下文交接
        }
        /* Reached when this thread is scheduled back onto its saved stack. */
        local_intr_restore(intr_flag);
    }
}
