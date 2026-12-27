#include <unistd.h>
#include <proc.h>
#include <syscall.h>
#include <trap.h>
#include <stdio.h>
#include <pmm.h>
#include <assert.h>
#include <error.h>
#include <vmm.h>
#include <kmalloc.h>
#include <clock.h>


static int sys_exit(uint64_t arg[]);
static int sys_fork(uint64_t arg[]);
static int sys_wait(uint64_t arg[]);
static int sys_exec(uint64_t arg[]);
static int sys_yield(uint64_t arg[]);
static int sys_kill(uint64_t arg[]);
static int sys_getpid(uint64_t arg[]);
static int sys_putc(uint64_t arg[]);
static int sys_pgdir(uint64_t arg[]);

static int sys_gettime(uint64_t arg[]){
    return (int)ticks*10;
}
static int sys_lab6_set_priority(uint64_t arg[]){
    uint64_t priority = (uint64_t)arg[0];
    lab6_set_priority(priority);
    return 0;
}
static int (*syscalls[])(uint64_t arg[]) = {
    [SYS_exit]              sys_exit,
    [SYS_fork]              sys_fork,
    [SYS_wait]              sys_wait,
    [SYS_exec]              sys_exec,
    [SYS_yield]             sys_yield,
    [SYS_kill]              sys_kill,
    [SYS_getpid]            sys_getpid,
    [SYS_putc]              sys_putc,
    [SYS_pgdir]             sys_pgdir,
    [SYS_gettime]           sys_gettime,
    [SYS_lab6_set_priority]  sys_lab6_set_priority,
};

#define NUM_SYSCALLS        ((sizeof(syscalls)) / (sizeof(syscalls[0])))

//lab5 function1 2512832
static int sys_exit(uint64_t arg[])
{
    return do_exit((int)arg[0]);
}

static int sys_fork(uint64_t arg[])
{
    return do_fork(0, current->tf->gpr.sp, current->tf);
}

static int sys_wait(uint64_t arg[])
{
    int *code_store = (int *)(uintptr_t)arg[1];
    if (code_store != NULL &&
        ((!trap_in_kernel(current->tf) && current->mm == NULL) ||
         !user_mem_check(current->mm, (uintptr_t)code_store,
                         sizeof(*code_store), 1))) {
        return -E_INVAL;
    }
    return do_wait((int)arg[0], code_store);
}

static int sys_exec(uint64_t arg[])
{
    const char *name = (const char *)(uintptr_t)arg[0];
    size_t len = (size_t)arg[1];
    const unsigned char *binary = (const unsigned char *)(uintptr_t)arg[2];
    size_t size = (size_t)arg[3];
    struct mm_struct *mm = current->mm;
    char name_copy[PROC_NAME_LEN + 1];

    /* Validate the full ranges, including overflow, before copying anything. */
    if ((!trap_in_kernel(current->tf) && mm == NULL) ||
        len == 0 || size == 0 ||
        !user_mem_check(mm, (uintptr_t)name, len, 0) ||
        !user_mem_check(mm, (uintptr_t)binary, size, 0)) {
        return -E_INVAL;
    }
    size_t name_len = len < PROC_NAME_LEN ? len : PROC_NAME_LEN;
    if (!copy_from_user(mm, name_copy, name, name_len, 0)) {
        return -E_INVAL;
    }
    name_copy[name_len] = '\0';

    /* do_execve may destroy the old mm before loading the ELF image. */
    /* This tree's kmalloc find_order rounds down: request a power of two. */
    size_t alloc_size = 1;
    while (alloc_size < size) {
        if (alloc_size > (size_t)-1 / 2) {
            return -E_NO_MEM;
        }
        alloc_size *= 2;
    }
    /* kmalloc's find_order takes a signed int in this repository. */
    if (alloc_size > 0x7fffffffU) {
        return -E_NO_MEM;
    }
    unsigned char *binary_copy = kmalloc(alloc_size);
    if (binary_copy == NULL) {
        return -E_NO_MEM;
    }
    if (!copy_from_user(mm, binary_copy, binary, size, 0)) {
        kfree(binary_copy);
        return -E_INVAL;
    }
    int ret = do_execve(name_copy, name_len, binary_copy, size);
    kfree(binary_copy);
    return ret;
}

static int sys_yield(uint64_t arg[])
{
    return do_yield();
}

static int sys_kill(uint64_t arg[])
{
    return do_kill((int)arg[0]);
}

static int sys_getpid(uint64_t arg[])
{
    return current->pid;
}

static int sys_putc(uint64_t arg[])
{
    cputchar((int)arg[0]);
    return 0;
}

static int sys_pgdir(uint64_t arg[])
{
    print_pgdir();
    return 0;
}

void syscall(void)
{
    struct trapframe *tf = current->tf;
    uint64_t num = tf->gpr.a0;
    uint64_t arg[5] = {
        tf->gpr.a1, tf->gpr.a2, tf->gpr.a3, tf->gpr.a4, tf->gpr.a5,
    };
    int ret = -E_INVAL;
    if (num < NUM_SYSCALLS && syscalls[num] != NULL) {
        ret = syscalls[num](arg);
    }
    current->tf->gpr.a0 = (intptr_t)ret;
}


