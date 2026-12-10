# 实验报告

## 实验基本信息

| 项目       | 内容                                 |
| -------- | ---------------------------------- |
| **实验名称** | Lab 5: 用户程序                        |
| **小组成员** | 2512973-王璐璐，2512832-薛钧，2513803-钱承瑞 |
| **完成日期** | 2026-12-07                         |

### 小组分工

练习如何分工？

| 成员          | 负责的练习/模块          |
| ----------- | ----------------- |
| 2512973-王璐璐 | 功能模块三及功能模块四       |
| 2512832-薛钧  | 功能模块一及challenge的2 |
| 2513803-钱承瑞 | 功能模块二及gdb调试       |

实验报告如何分工？

| 成员          | 负责的版块                     |
| ----------- | ------------------------- |
| 2512973-王璐璐 | 实验整体逻辑分析，功能模块三，功能模块四      |
| 2512832-薛钧  | 功能模块一，challenge的2及实验总结与收获 |
| 2513803-钱承瑞 | 功能模块二及测试与验证               |

---

## 一、实验目的

<!-- 说明本次实验的主要目标和预期成果 -->

本实验的主要目的是：

- 了解第一个用户进程创建过程
- 了解系统调用框架的实现机制
- 了解ucore如何实现系统调用sys_fork/sys_exec/sys_exit/sys_wait来进行进程管理

---

## 二、实验环境

你们使用的 AI 工具

| 成员          | AI 编程工具         | 底层模型         | 备注  |
| ----------- | --------------- | ------------ | --- |
| 2512973-王璐璐 | vs code的codex插件 | gpt-6.1sol-中 |     |
| 2512832-薛钧  | vs code的codex插件 | gpt-6.0sol-中 |     |
| 2513803-钱承瑞 | cherry studio   | gpt-6.0sol-中 |     |

**说明：**

- **AI 编程工具**：指具体使用的终端工具、编辑器插件、桌面应用或浏览器界面
- **底层模型**：指该工具使用的大语言模型及版本

---

## 三、实验整体逻辑分析

### 2.1 本章节的逻辑主线

本章围绕用户进程管理展开，核心是让用户程序能够运行在操作系统之上，并通过受控的接口获得内核服务。相比实验四只能运行共享内核地址空间的内核线程，本实验进一步建立用户地址空间、装载用户程序，并完成用户态与内核态之间的切换。

整个实验可以理解为一条进程生命周期链路：内核加载并启动用户程序；用户程序通过系统调用请求服务；内核支持进程复制、调度和终止；进程结束后，其资源由退出与等待机制共同回收。系统调用连接用户程序与内核，页表和虚拟内存结构管理运行空间，调度与上下文切换负责分配 CPU，进程状态和父子关系则保证创建、运行、退出和回收能够衔接。

本实验的用户程序预先嵌入内核镜像，启动时由内核解析 ELF 并建立映射，不依赖文件系统从磁盘读取可执行文件。这使实验能够集中验证用户进程管理的基本机制。

### 2.2 功能的逐步实现

1. 首先建立系统调用通道

完善用户态 ecall 的异常处理、系统调用分发和各 sys_* 接口，使用户程序能够按照约定传递系统调用号与参数，并获取内核返回结果。

首先建立这一通道，是因为用户态不能直接调用内核函数。后续的 fork、wait、exit、yield 和 kill 都需要通过它进入内核。同时，必须检查用户指针和系统调用编号，防止非法请求破坏内核状态。

2. 接着加载并启动第一个用户进程

在已有内核线程机制上，由 initproc 创建过渡执行流，通过 exec 相关接口装载用户程序。内核解析 ELF，建立 VMA 和页表映射，准备代码、数据和用户栈，并设置用户态入口及 trapframe，最终通过陷阱返回进入用户态。

这一阶段把系统调用通道与真实用户程序连接起来。程序不仅要装入内存，还必须具有正确的权限、栈和特权状态，因此需要同步完善用户态陷阱入栈与返回机制。exec 替换的是当前进程的程序映像，本身不创建新的 PID。

3. 然后实现用户进程复制

完善 do_fork、copy_mm、dup_mmap 和 copy_range，使已有进程能够创建子进程。普通 fork 为子进程建立独立的控制块、内核栈、执行现场和用户内存副本，并实现父进程返回子 PID、子进程返回 0 的语义；共享地址空间路径则通过引用计数管理共同持有的 mm。

有了可运行的用户进程之后，才能进一步验证复制出的子进程是否继承正确内容、能否独立运行，以及父子写入是否相互隔离。复制成功的子进程还需要接入进程关系和调度链表，才能真正获得 CPU。

4. 最后完善退出与进程控制

实现退出、主动让出 CPU 和延迟终止请求，并与 do_wait 配合。退出进程释放自身地址空间引用、记录退出码、进入僵尸态并通知父进程；父进程等待后完成 PCB 和内核栈的最终回收。尚未回收的子进程交给 initproc 收养。

这一阶段使进程生命周期闭合，避免资源泄漏和僵尸进程无人回收。主动让出 CPU 依赖调度请求检查，终止持续自旋的用户进程还依赖时钟调度，使其他进程能够重新运行，并让目标在安全检查点完成退出。

以上是逻辑上的实现顺序，实际开发中需要交叉联调：第一个用户进程的启动依赖创建机制，等待回收依赖退出机制，系统调用则连接各模块。基础功能完成后，扩展练习 COW 可以进一步将 fork 时的立即复制改为页面共享，在首次写入时通过缺页异常完成必要复制。

---

## 四、实验内容与实现

<!-- 
说明：本部分按照 exercises 文档中的练习顺序组织
每个功能模块或者练习中可能包含多项任务，请根据实际情况调整
-->

### 功能模块：[用户态系统调用功能]

**负责人：** [2512832-薛钧]

#### 模块功能描述

**需要实现/修改的函数：**

```c
// 列出本模块涉及的所有函数签名
// kern/trap/trap.c
void exception_handler(struct trapframe *tf);

// kern/syscall/syscall.c
void syscall(void);
static int sys_exit(uint64_t arg[]);
static int sys_fork(uint64_t arg[]);
static int sys_wait(uint64_t arg[]);
static int sys_exec(uint64_t arg[]);
static int sys_yield(uint64_t arg[]);
static int sys_kill(uint64_t arg[]);
static int sys_getpid(uint64_t arg[]);
static int sys_putc(uint64_t arg[]);
static int sys_pgdir(uint64_t arg[]);

// kern/mm/pmm.c：为 sys_pgdir 补齐页表输出
static void print_pgdir_level(pde_t *table, int level, uintptr_t prefix);
void print_pgdir(void);
```

**功能说明：**

在系统中的作用： 建立用户程序请求内核服务的通道。用户态通过 ecall 触发异常，内核识别系统调用号、分发请求，并将结果写回用户态寄存器。
主要场景： 处理 exit、fork、wait、exec、yield、kill、getpid、字符输出和页表打印；拒绝非法调用号，检查 wait、exec 使用的用户地址。
模块交互： 异常处理将用户态 ecall 交给系统调用分发器；各 sys_* 函数调用进程管理、虚拟内存、控制台及页表管理接口。实际的进程创建、程序装载和退出回收由其他模块完成。

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

```markdown

[PROMPT]
请在 D:\develop\os\RISCV\lab5\lab5_new 中实现 Lab 5 练习的
“功能模块一：用户态系统调用功能”。先阅读指导书的 Lab 5
练习和“系统调用实现”章节，并核对当前仓库接口。

重点处理 kern/trap/trap.c 的 exception_handler，以及
kern/syscall/syscall.c 的 syscall 和各 sys_* 函数。

[RELY]
实现前核对：
- libs/unistd.h 中的系统调用编号；
- user/libs/syscall.c 中 a0 传调用号、a1～a5 传参数、
  ecall 后从 a0 获取返回值的约定；
- trapframe、CAUSE_USER_ECALL 和 current->tf 的实际定义；
- do_exit、do_fork、do_wait、do_execve、do_yield、do_kill 的真实签名；
- user_mem_check、copy_from_user 等用户内存接口；
- 控制台输出及 Sv39 页表相关接口；
- tools/test_lab5.c 中模块一的测试断言。

不要照搬其他版本 ucore 的字段或函数。

[SPECIFICATION]
1. exception_handler 仅在 CAUSE_USER_ECALL 时将 epc 前移
   4 字节并调用 syscall；其他异常按原有语义处理。
2. syscall 从 current->tf 的 a0 取得调用号，从 a1～a5
   取得参数。检查调用号范围与分发表项；非法调用返回
   -E_INVAL，结果写回 a0。
3. 实现 sys_exit、sys_fork、sys_wait、sys_exec、
   sys_yield、sys_kill、sys_getpid、sys_putc、sys_pgdir。
   按当前仓库接口转发调用，不替其他模块实现 do_* 函数。
4. 对 wait 的退出码地址及 exec 的名称、ELF 数据进行
   合法性和权限检查；需要保留的数据先安全复制到内核内存。
5. sys_pgdir 必须实际输出当前进程的页表信息，不能仅返回
   -E_UNIMP。若 print_pgdir 只有声明没有定义，请在
   kern/mm/pmm.c 中补齐所需的最小 Sv39 页表遍历实现，
   并由 sys_pgdir 调用。

[GUARANTEE]
调用链应为：用户态封装 → ecall → exception_handler →
syscall → sys_* → 对应内核接口。合法结果写回 a0；
非法调用号返回 -E_INVAL；ecall 的 epc 只前移一次。
保留模块标记，不修改用户态调用约定和系统调用编号。
完成后说明修改文件、验证命令与结果，不把依赖其他模块
才能运行的整体测试冒充模块一的独立测试结果。

```

#### 实现迭代过程

本模块的实现经历了 [1] 次迭代，过程如下：

如果没有问题：

**最终结果：**

经过 [1] 次迭代，该模块最终：

- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期

---

### 功能模块：创建加载第一个用户进程功能

**负责人：** 2513803-钱承瑞

#### 模块功能描述

**需要实现/修改的函数：**

```c
static int init_main(void *arg) (kern/process/proc.c)  
static struct proc_struct *alloc_proc(void) (kern/process/proc.c)  
int kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags) (kern/process/proc.c)  
int do_wait(int pid, int *code_store) (kern/process/proc.c)  
static int user_main(void *arg) (kern/process/proc.c)  
static int kernel_execve(const char *name, unsigned char *binary, size_t size) (kern/process/proc.c)  
int do_execve(const char *name, size_t len, unsigned char *binary, size_t size) (kern/process/proc.c)  
static int load_icode(unsigned char *binary, size_t size) (kern/process/proc.c)
```

**功能说明：**

- 该模块在整个系统中的作用：责将内核线程转换为能够在用户态执行的进程，完成第一个用户程序的选择、ELF 装载、地址空间建立和执行现场准备，并在用户进程退出后完成等待与回收，使系统具备运行用户程序的基本能力。

- 需要处理的主要场景：始化进程控制块并创建过渡内核线程；装载用户程序的代码、数据和用户栈；替换旧地址空间，设置用户入口、栈指针和特权状态；处理非法程序映像及资源不足时的清理；等待子进程退出并回收僵尸进程，保持启动后的内核状态稳定。

- 与其他模块的交互关系：进程创建模块协作建立线程及父子关系；与虚拟内存、页表和物理内存管理模块协作完成程序映射、权限设置及资源回收；通过陷阱返回模块进入用户态，通过调度器分配 CPU；与退出模块配合，由 do_wait 完成子进程的最终回收。

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

```markdown
[PROMPT]

在现有 riscv64-ucore Lab5 工程中，完成练习中的功能模块二：
创建并加载第一个用户进程。

请先阅读指导书及当前工程，确认进程控制块、父子进程关系、内核线程入口、
ELF 文件结构、虚拟内存接口和 Trap 返回路径，再实际修改代码。

需要实现或完善的函数均位于 kern/process/proc.c：

static struct proc_struct *alloc_proc(void);
int kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags);
static int load_icode(unsigned char *binary, size_t size);
int do_execve(const char *name, size_t len,
              unsigned char *binary, size_t size);
int do_wait(int pid, int *code_store);
static int kernel_execve(const char *name,
                         unsigned char *binary, size_t size);
static int user_main(void *arg);
static int init_main(void *arg);

目标是形成以下启动链：

内核初始化
→ 创建 init_main 所在的内核线程
→ 创建 user_main 过渡线程
→ kernel_execve
→ do_execve
→ load_icode
→ 准备用户态现场
→ 通过 Trap 返回机制进入用户程序。

同时实现父进程等待子进程、回收僵尸进程的逻辑。

仅修改模块二对应的函数及其必要的局部宏、声明或头文件。
不要擅自实现其他成员负责的系统调用分发、进程复制、退出或调度模块，
不要实现 COW Challenge，不修改官方测试来制造通过结果。

[RELY]

以实际工程中的接口和定义为准，可复用：

1. 进程与上下文结构

- struct proc_struct
- struct context
- struct trapframe
- current、idleproc、initproc
- proc_list、hash_list
- PROC_UNINIT、PROC_SLEEPING、PROC_RUNNABLE、PROC_ZOMBIE
- WT_CHILD、PF_EXITING
- CLONE_VM

2. 进程管理接口

- kmalloc()、kfree()
- memset()、memcpy()
- do_fork()
- setup_kstack()、put_kstack()
- setup_pgdir()、put_pgdir()
- find_proc()
- set_links()、remove_links()
- hash_proc()、unhash_proc()
- set_proc_name()
- schedule()、wakeup_proc()
- do_exit()
- local_intr_save()、local_intr_restore()

3. 地址空间和用户内存接口

- struct mm_struct、struct vma_struct
- mm_create()、mm_destroy()
- mm_map()
- mm_count_inc()、mm_count_dec()
- lock_mm()、unlock_mm()
- exit_mmap()
- user_mem_check()
- copy_from_user()、copy_to_user()
- pgdir_alloc_page()
- page2kva()
- boot_pgdir_va、boot_pgdir_pa
- PADDR()、KERN_ACCESS()
- 当前版本的 RV64 Sv39 页表装载接口和 flush_tlb()

4. 用户程序与 ELF 接口

- struct elfhdr、struct proghdr
- ELF_MAGIC、ELF_PT_LOAD、ELF_PF_R/W/X
- KERNEL_EXECVE、KERNEL_EXECVE2
- Makefile 生成的用户 ELF 嵌入符号
- USERBASE、USTACKTOP、USTACKSIZE、PGSIZE
- PTE_U、PTE_R、PTE_W、PTE_X、PTE_A、PTE_D
- VM_READ、VM_WRITE、VM_EXEC、VM_STACK

5. 线程入口与返回机制

- kernel_thread_entry：按照框架约定从 s0 取得函数地址，
  从 s1 取得参数，再组织普通函数调用。
- forkrets：接收 trapframe 地址，衔接 __trapret。
- __trapret、RESTORE_ALL、sret：恢复寄存器与返回状态。
- SSTATUS_SPP、SSTATUS_SPIE、SSTATUS_SIE。

注意：S 态 ecall 在当前 OpenSBI 环境中通常属于 SBI 调用路径，
不能直接假定它会进入处理 U 态系统调用的分发函数。

[GUARANTEE]

保持现有公开接口和函数签名不变，保留课程要求的注释与身份标记，
不编造姓名、学号或历史 AI 交互记录。

实现应保证：

- PCB 关键字段得到确定性初始化。
- 内核线程的函数、参数和初始现场符合当前入口约定。
- 用户 ELF 被正确校验、装载，BSS 被清零，权限和用户栈正确建立。
- 成功加载后，trapframe 指向用户入口，并配置正确的用户态返回状态。
- exec 替换时按所有权和引用计数处理旧地址空间。
- wait 正确区分无子进程、存活子进程和僵尸子进程。
- 失败路径不发布半完成的新地址空间，并调用相应资源清理接口。
- kernel_execve 成功后通过统一恢复出口进入用户程序，
  而不是继续返回旧内核线程的普通执行流。

若现有前置模块缺失或存在缺陷，应明确报告。
不得通过修改其他成员模块或替换官方测试掩盖问题。

[SPECIFICATION]

一、alloc_proc()

- 使用 kmalloc() 分配 PCB，失败返回 NULL。
- 清零结构体，避免未初始化字段影响后续创建过程。
- 设置 state=PROC_UNINIT、pid=-1、pgdir=boot_pgdir_pa。
- 初始化 list_link 和 hash_link。
- 确保 mm、tf、parent、context、exit_code、wait_state、
  cptr、yptr、optr 等实际字段处于安全初始状态。

二、kernel_thread()

- 构造并清零临时 trapframe。
- 按当前 kernel_thread_entry 约定：
  s0 保存目标函数地址，s1 保存参数。
- epc 设置为 kernel_thread_entry。
- 初始状态设置 SPP、SPIE，清除 SIE。
- 调用 do_fork(clone_flags | CLONE_VM, 0, &tf)。
- 返回创建结果，不直接执行目标函数。

三、load_icode()

1. ELF 校验

- 检查输入大小、ELF magic、ELF64、小端、版本、
  RISC-V 架构、可执行文件类型及头结构尺寸。
- 检查程序头表和各段文件范围，防止越界及整数溢出。
- 保证 filesz<=memsz，地址范围合法，对齐关系正确。
- 拒绝不支持的重叠 LOAD 映射。
- 入口必须位于可执行 LOAD 段内，并满足指令地址对齐要求。
- 不允许生成 RISC-V 不合法的仅写不可读页表权限。

2. 建立内存映像

- 创建 mm 和用户页表，保留框架要求的内核映射。
- 按 LOAD 段建立 VMA 和物理页映射。
- 先清零页面，再复制文件对应内容，正确处理非页对齐段和 BSS。
- 根据 ELF 段属性设置用户访问及读、写、执行权限。

3. 用户栈和返回现场

- 建立用户栈 VMA，保留底部 guard 页。
- 按本次实现方案预分配其余栈页，避免依赖尚未实现的按需缺页分配。
- 成功后设置 current->mm、current->pgdir 并装载正确的 Sv39 页表。
- 完成相应 TLB 同步和指令流同步。
- 清理并设置 current->tf：
  用户 sp=USTACKTOP，epc=ELF 入口；
  清除 SPP、SIE，设置 SPIE。

4. 失败处理

- 在新地址空间准备完成前，不将其发布为 current 的有效 mm。
- 失败时按已取得资源的所有权清理映射、页表和 mm。
- 如底层 exit_mmap/exit_range 存在回收缺陷，
  单独记录依赖风险，不将替代测试桩的结果称为真实页表回收通过。

四、do_execve()

- 在旧地址空间仍有效时检查并复制进程名称，限制名称长度。
- 本实验 binary 参数限定为有效的内核嵌入 ELF 缓冲区，
  不接受任意用户缓冲区。
- 回收旧 mm 前切换到启动页表，避免继续使用即将释放的页表。
- 减少旧 mm 引用，最后引用释放时调用现有回收接口。
- 调用 load_icode() 建立新映像，成功后更新进程名。
- 加载失败按框架约定进入 do_exit()，不继续执行已失效的旧映像。

五、kernel_execve()

- 准备完整的初始 trapframe，并使 current->tf 指向它。
- 调用 do_execve()。
- 成功后进入 forkrets → __trapret → RESTORE_ALL → sret，
  使用新现场进入用户态，不返回旧内核线程调用路径。
- 不用 S 态 ecall 冒充 U 态系统调用。
- 明确该流程依赖正确实现的用户态/内核态 Trap 返回和栈切换机制。

六、user_main()

- 作为过渡内核线程，选择要执行的嵌入用户程序。
- 默认使用 KERNEL_EXECVE(hello)。
- 定义 TEST 时使用框架对应的 TESTSTART/TESTSIZE。
- 核对符号与实际 Makefile 产物一致。
- exec 成功后不继续执行旧函数；失败按框架报错。

七、init_main()

- 创建执行 user_main 的内核线程。
- 检查创建结果，失败时明确报错。
- 使用 do_wait() 等待并回收后续子进程。
- 继续承担 init 的收尾和收养职责，不调用禁止 init 退出的 do_exit()。
- 不输出伪造的官方测试 PASS 信息。

八、do_wait()

- 遵循本课程协议：
  pid=0 等待任意子进程；
  pid>0 等待指定子进程；
  pid<0 返回 -E_BAD_PROC。
- code_store 非空时检查其写入合法性。
- 指定 PID 必须确实是当前进程的子进程。
- 找到僵尸子进程后，先正确写回退出码，再解除哈希和亲缘链接，
  回收内核栈与 PCB。
- 写回失败时保留待回收子进程，不丢失退出信息。
- 没有符合条件的子进程时返回 -E_BAD_PROC。
- 存在尚未退出的子进程时，在中断保护区内设置
  PROC_SLEEPING 和 WT_CHILD，再调度；被唤醒后重新检查。
- 等待中检测到 PF_EXITING 时，按框架约定进入退出处理。
- 不将本地关中断描述为完整 SMP 同步。

九、验证与交付

- 使用已有课程工具链交叉编译目标源码。
- 构建真实用户 ELF，核对入口、段信息和嵌入符号。
- 对实际函数体进行隔离测试，覆盖正常加载、BSS、
  权限、用户栈、初始现场、畸形 ELF、分配失败和 wait 分支。
- 明确标注 host 桩与真实 QEMU/MMU 验证的区别。
- 整工程被前置缺口阻断时，保留实际错误，
  不宣称完整 Lab5、用户态运行或全部评分通过。
- 提供源码、真实日志、修改范围核验，以及 GDB 操作指南；
  指南区分已实测的连接步骤与依赖集成后才能执行的断点流程。
```

#### 实现迭代过程

本模块的实现经历了 1 次迭代，过程如下：

**最终结果：**

经过 1 次迭代，该模块最终：

- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期

### 功能模块： 复制用户进程功能

**负责人：** 2512973-王璐璐

#### 模块功能描述

**需要实现/修改的函数：**

```c
int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf)(kern/process/proc.c)  
static int copy_mm(uint32_t clone_flags, struct proc_struct *proc) (kern/process/proc.c)  
int dup_mmap(struct mm_struct *to, struct mm_struct *from) (kern/mm/vmm.c)  
int copy_range(pde_t *to, pde_t *from, uintptr_t start, uintptr_t end, bool share) (kern/mm/pmm.c)


```

#### 功能说明：

- 该模块在整个系统中的作用：负责从父进程创建子进程，为子进程建立独立的控制块、内核栈和执行现场，并按创建标志共享或复制用户地址空间，使子进程能够被独立调度。

- 需要处理的主要场景：普通 fork 时，父子进程初始内存内容一致、后续写入相互独立；设置 CLONE_VM 时共享地址空间；创建内核线程时不建立独立用户地址空间。此外，需要处理资源不足时的回滚，保证没有内存泄漏或半初始化进程。

- 与其他模块的交互关系：与内存管理模块协作，维护 VMA、页表、物理页面和引用计数；与上下文构造模块协作，实现父进程返回子 PID、子进程返回 0；与进程管理和调度模块协作，将完整创建的子进程加入管理结构并置为可运行。

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

```markdown
[PROMPT]

任务：
完善用户进程复制能力，使系统能够从父进程创建可独立调度的子进程。子进程拥有独立的进程控制块、内核栈和执行现场，并根据创建标志共享父进程地址空间，或获得初始内容相同、后续修改相互独立的用户地址空间。

目标文件及职责：
kern/process/proc.c：创建子进程，处理地址空间继承及进程管理关系。
kern/mm/vmm.c：复制虚拟内存区域。
kern/mm/pmm.c：复制页面内容及映射，或按接口约定共享页面。

操作要求：
必须在项目中修改实际文件，在对应位置补全或更新实现，保留已有逻辑。

修改前核对目标函数和直接依赖的声明、定义及调用关系。已有函数原位更新，每个函数只能保留一个定义；不得整段复制旧实验代码，覆盖当前实验的用户进程实现。

本模块负责进程复制，不负责程序加载、退出等待、时钟调度、页面置换或写时复制。允许增加必要的内部 static 辅助函数，不改变公开接口、结构体布局、内存分配算法或测试代码。

输出要求：
以工程真实代码和以下规格为准完成实现，说明资源所有权、失败回滚及验证结果。发现前置接口缺失或行为不一致时，明确报告，不用替代依赖的独立测试结果冒充实际工程已经可运行。

[RELY]

一、进程与执行现场

相关结构体：
struct proc_struct
struct context
struct trapframe

相关字段：
state、pid、parent、kstack、mm、pgdir、context、tf、cptr、yptr、optr、list_link、hash_link。

相关接口：
alloc_proc、setup_kstack、put_kstack、copy_thread、get_pid、hash_proc、set_links、wakeup_proc、kfree。

set_links 已负责加入 proc_list、维护父子及兄弟关系、增加 nr_process，不应重复完成这些操作。

copy_thread 用于建立独立 trapframe 和切换上下文。新进程通过已有 forkret、forkrets、__trapret 恢复链路开始执行。

二、地址空间与页面

struct mm_struct 的相关成员：
mmap_list、mmap_cache、pgdir、map_count、mm_count、mm_lock。

struct vma_struct 的相关成员：
vm_mm、vm_start、vm_end、vm_flags、list_link。

VMA 范围为左闭右开区间：
[vm_start, vm_end)

mm->pgdir 是内核可访问的根页表指针。
proc->pgdir 保存根页表物理地址。
mm_count 表示持有该地址空间的进程引用数，与物理页的 Page 引用计数不同。

相关接口：
mm_create、mm_destroy、mm_count_inc、mm_count_dec、lock_mm、unlock_mm、setup_pgdir、put_pgdir、exit_mmap、vma_create、insert_vma_struct、get_pte、page_insert、alloc_page、free_page、pte2page、page2kva、PADDR、memcpy。

相关宏：
CLONE_VM、PGSIZE、PTE_V、PTE_USER、USER_ACCESS、MAX_PROCESS。

PTE_USER 是权限位掩码，不能据此给目标页面增加源映射没有的权限。
page_insert 已维护成功映射的物理页引用计数。
get_pte 返回非空指针，不代表该位置已有有效映射。

三、实验约定

使用 RV64、Sv39 和普通 4 KiB 用户页面。
普通 fork 立即复制已有页面，不实现写时复制。
内核线程没有独立用户 mm，使用共享内核页表。
根页表初始化接口负责保留框架要求的内核映射。

使用工程已有错误码：
-E_NO_MEM
-E_NO_FREE_PROC
-E_INVAL

资源清理接口的引用计数前提和释放范围必须依据真实实现核对，不能假定销毁 mm 描述就等于释放全部页面和页表。

[GUARANTEE]

必须实现或完善：

kern/process/proc.c：
int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf);
static int copy_mm(uint32_t clone_flags, struct proc_struct *proc);

kern/mm/vmm.c：
int dup_mmap(struct mm_struct *to, struct mm_struct *from);

kern/mm/pmm.c：
int copy_range(pde_t *to, pde_t *from, uintptr_t start, uintptr_t end, bool share);

保持签名和 copy_mm 的 static 属性。
辅助函数只服务本模块，不新增无关公开接口。

[SPECIFICATION]

do_fork

Pre-Condition：
current、tf 有效。
进程控制块、内核栈、上下文及调度接口可用。
父进程地址空间与进程关系有效。

Post-Condition：
成功时父进程得到子 PID，子进程恢复时 a0 为 0。
子进程拥有独立 PCB、内核栈、trapframe 和 context。
PID 哈希、普通进程链表及父子、兄弟关系一致。
初始化完整后，子进程才进入 PROC_RUNNABLE。
父进程的原执行现场不被破坏。

Case 1：
数量和资源允许时，生成完整的可调度子进程，地址空间继承方式符合 clone_flags。

Case 2：
进程数量达到上限时，返回 -E_NO_FREE_PROC，不发布子进程，不改变进程总数。

Case 3：
创建中途失败时，返回错误并释放本次获得的资源，不留下错误的 mm 引用、内存分配或管理节点。

Requirements：
全局发布保持原子性，调度器不能观察到半初始化进程。
地址空间复制不能使整个过程长期关闭中断。
失败回滚不能破坏父进程及其他共享者的资源。

copy_mm

Pre-Condition：
proc 尚未发布。
current->mm 可以为 NULL。

Post-Condition：
成功时，子进程 mm 和根页表符合共享或复制语义。
每个持有 mm 的进程恰好贡献一份引用。
失败时，父地址空间不变，目标资源和引用能够完整回收。

Case 1：
父进程没有用户 mm 时，子进程也不建立用户 mm，使用共享内核页表。

Case 2：
设置 CLONE_VM 时，父子共享同一个 mm 和页表，引用计数增加一次，不复制 VMA 和数据页。

Case 3：
父进程具有 mm 且未设置 CLONE_VM 时，子进程获得独立地址空间。初始区域、页面内容和访问属性与父进程一致，后续写入相互独立。

Case 4：
复制失败时，释放目标已经获得的资源，不错误减少父进程原有引用。

Requirements：
复制期间源地址空间保持稳定，所有完成和失败路径都不遗留锁。
明确部分结果的清理责任，避免上下层重复释放。
用户页面复制不改变共享内核映射。

dup_mmap

Pre-Condition：
to、from 不同且有效，根页表有效。
目标用户区域为空，源地址空间受到稳定保护。

Post-Condition：
目标 VMA 为独立对象，范围、属性和顺序与源一致。
所属 mm 指向 to，map_count 与实际区域数一致。
区域内已有页面完成独立复制，空洞保持未映射。
源结构不变。

Case 1：
源没有 VMA 时，返回成功，目标保持为空。

Case 2：
存在多个 VMA 时，目标区域有序、无重叠，区域间空洞不产生额外映射。

Case 3：
复制失败时返回错误，部分目标结果仍能由上层完整清理，不能遗留无管理归属的映射。

Requirements：
不能把父 VMA 对象或链表节点直接加入目标地址空间。
本函数采用普通 fork 的独立页面复制语义。

copy_range

Pre-Condition：
源、目标根页表不同且有效。
[start, end) 合法、页对齐。
目标范围没有有效映射。
本接口仅处理本实验支持的普通用户页。

Post-Condition：
源有效页面在目标相同虚拟地址形成对应映射，权限不扩大。
源未映射位置在目标仍未映射。
源内容和映射不变。

Case 1：
share 为假时，目标使用独立物理页，每页完整继承 PGSIZE 字节内容。

Case 2：
share 为真时，目标复用源物理页，引用计数正确增加，后续页面内容变化具有共享语义。

Case 3：
源页表路径缺失或映射无效时，不为对应空洞分配目标数据页。

Case 4：
分配或建立映射失败时返回错误；尚未交给映射管理的新页不得泄漏，部分成功映射能够由上层清理。

Requirements：
普通 fork 使用独立复制语义。
CLONE_VM 共享整个 mm，与 share 控制单页共享应明确区分。
页面遍历有界，不溢出、不越过 end。
不重复维护 page_insert 已处理的引用计数。

模块验收：
实际工程编译、链接成功，目标及辅助函数没有重复定义。
验证内核线程、CLONE_VM、普通 fork 三条路径。
验证子进程返回值、父子写入隔离、权限、空洞及多个 VMA。
验证各资源分配失败后的回滚、引用计数和管理关系。
前置模块完整时，通过真实用户程序验证 fork、调度、退出及 wait。
不得只凭编译成功、一次输出或使用替代依赖的测试认定模块完成。
```

#### 实现迭代过程

本模块的实现经历了 2 次迭代，过程如下：

---

##### 第一次迭代

如果设计的prompt生成代码后出现问题：

**遇到的问题：**

- 问题1：提示词将 alloc_proc、copy_thread 等接口作为已有依赖，但工程中部分接口只有声明、没有实现。独立测试使用了替代依赖，因此测试通过不能证明整个工程能够编译和运行。
- 问题2：失败回滚需要释放部分复制的页面和页表。检查发现，已有页表回收接口对稀疏映射和部分范围的处理存在缺陷，直接依赖它可能造成泄漏或错误释放。

**问题解决策略：**

- 针对问题1：在 [PROMPT] 中增加前置接口核查要求，明确检查声明、定义和调用关系；在验证要求中区分独立测试、工程构建和真实用户程序运行。
- 针对问题2：在 [SPECIFICATION] 中明确部分复制结果的所有权和清理责任，要求失败后所有新增资源均可回收，且不能破坏父进程资源；允许复用经过验证的内部清理辅助函数。

##### 第二次迭代

如果设计的prompt生成代码后出现问题：

**遇到的问题：**

- 问题1：部分前序初始化、调度和页表接口遗漏，导致链接失败。首次用户态联调还暴露了陷阱返回时 sscratch 协议不完整的问题。

**问题解决策略：**

- 针对问题1：在 [RELY] 中明确前序接口及首次执行恢复链路的依赖；要求对合并后的实际工程进行编译、链接和用户态运行验证，发现跨模块依赖问题时明确报告。

**最终结果：**

经过 2 次迭代，该模块最终：

- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期

**关键改进点总结：**

1. 明确前置接口必须核实，不能只依据函数声明。
2. 明确共享 mm 与独立复制的区别，以及不同层次的引用计数。
3. 明确失败回滚的资源所有权，避免泄漏和重复释放。
4. 增加工程序列完整性检查和真实用户态运行验证。

### 功能模块：其余系统调用功能

**负责人：**2512973-王璐璐

**需要实现/修改的函数：**

```c
int do_exit(int error_code) (kern/process/proc.c)  
int do_yield(void) (kern/process/proc.c)  
int do_kill(int pid) (kern/process/proc.c)
```

**功能说明：**

- 该模块在整个系统中的作用：负责进程退出、主动让出 CPU 和终止请求处理，与等待回收机制共同完成进程生命周期管理。

- 需要处理的主要场景：程正常退出或被终止时，释放自身地址空间引用、保存退出码并进入僵尸状态；唤醒等待的父进程，将未回收子进程交给 initproc；yield 登记调度请求，kill 登记延迟退出请求，并区分非法 PID、受保护目标和不同等待状态。

- 与其他模块的交互关系：系统调用模块衔接 exit、yield、kill 请求；与内存管理模块协作回收地址空间；与 do_wait 协作完成僵尸进程的最终回收；与时钟中断、陷阱返回检查点和调度器协作，使调度与终止请求得到实际处理。

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

```markdown
[PROMPT]

任务：
完善普通进程的退出、主动让出 CPU 和延迟终止请求，使进程结束后能够被父进程等待回收，并与调度检查点、孤儿收养和共享地址空间管理保持一致。

目标文件及职责：
kern/process/proc.c：进程退出、yield、kill 及退出后的资源回收验证。

操作要求：
必须修改项目实际文件，已有函数原位更新，不重复定义，不删除前序实验接口。

核心实现范围为 do_exit、do_yield、do_kill。允许在同文件的 init_main 中补齐真实资源回收检查；若既有时钟中断缺少本实验需要的调度请求，允许在 kern/trap/trap.c 的时钟处理分支补齐这一协作点，不重写调度策略或陷阱分发框架。

不负责重写 do_wait、页表管理器、物理内存分配器或用户程序。若资源统计受内核堆缓存影响，应明确识别缓存与泄漏的区别；需要其他模块支持时说明原因，不得仅补成功打印或绕过检查。

保留公开接口、PCB 布局、等待状态编码、内存分配算法和评分脚本。允许添加必要的内部辅助函数。

输出要求：
以真实工程和下面的行为规格为准，说明状态变化、资源所有权、错误码、协作点及验证结果。区分独立测试、真实用户程序运行和完整评分结果，不夸大验证范围。

[RELY]

一、进程状态与关系

相关字段：
state、flags、need_resched、mm、pgdir、exit_code、wait_state、parent、cptr、yptr、optr、list_link、hash_link。

相关对象和常量：
current、idleproc、initproc、MAX_PID。
PROC_SLEEPING、PROC_RUNNABLE、PROC_ZOMBIE。
PF_EXITING = 0x00000001。
WT_INTERRUPTED = 0x80000000。
WT_CHILD = 0x00000001 | WT_INTERRUPTED。

PF_EXITING 表示退出请求，不等于完成退出。
可中断等待通过 wait_state & WT_INTERRUPTED 判断。
兄弟关系以 set_links、remove_links 的真实约定为准。

二、相关接口

find_proc、schedule、wakeup_proc、local_intr_save、local_intr_restore。
mm_count_dec、exit_mmap、put_pgdir、mm_destroy。
boot_pgdir_pa、write_csr、flush_tlb、SATP_MODE_SV39、RISCV_PGSHIFT。
nr_free_pages，以及工程实际提供的内核堆统计或缓存回收能力。

wakeup_proc 使睡眠目标进入可运行状态并清除等待状态，不允许唤醒僵尸。

proc->pgdir 是根页表物理地址，mm->pgdir 是内核可访问的页表指针。
最后一份 mm 引用释放后，才能销毁对应地址空间。
清理当前根页表前，CPU 必须已使用有效内核页表并完成必要的地址转换同步。

do_wait 负责最终移除管理关系、获取退出码、释放子进程 PCB 和内核栈，do_exit 不得提前代替它完成这些操作。

三、调度和退出检查点

trap 返回用户态前：
发现 PF_EXITING 时执行 do_exit(-E_KILLED)。
发现 need_resched 时执行 schedule。

时钟中断应能够提出调度请求，使不主动 yield 的用户进程也不会永久占用 CPU。请求应在既有安全检查点被处理，不要求直接在中断处理函数中切换。

因此，yield 和 kill 仅登记请求并不意味着立即切换或立即销毁资源，但系统必须具有可到达的处理检查点。

四、错误码

pid <= 0 或 pid >= MAX_PID：
-E_INVAL。

合法 PID 查无进程：
-E_BAD_PROC。

受保护目标、重复退出请求或僵尸目标：
-E_INVAL。

成功登记退出请求：
0。

五、资源回收验证

用户进程全部退出并被回收后，应恢复到只有基础内核进程存在的状态，子进程关系和相关资源保持一致。

SLOB 等内核堆可能缓存空闲页面。物理空闲页减少不一定等于泄漏，统计方式必须明确处理这类缓存，不能使用固定补偿值或忽略差异。

“init check memory pass.” 只能在真实资源和状态检查通过后输出。

[GUARANTEE]

必须实现或完善：

int do_exit(int error_code);
int do_yield(void);
int do_kill(int pid);

必要时完善以下已有协作位置：
kern/process/proc.c 中 init_main 的资源回收检查。
kern/trap/trap.c 中时钟中断的重调度请求。

保持原接口。do_exit 正常路径不得返回调用者。
不新增信号系统，不同步强制销毁其他进程。

[SPECIFICATION]

do_exit

Pre-Condition：
current 有效，initproc 已建立。
普通进程具有有效父进程。
地址空间引用计数及清理接口可用。
调用时未持有不允许跨退出保留的锁。

Post-Condition：
退出码被保存，当前进程成为 PROC_ZOMBIE，不再继续普通执行。
自身 mm 引用已解除，最后引用对应资源得到完整回收。
等待子进程的父进程获得必要唤醒。
全部未回收子进程转交 initproc。
PCB、内核栈及等待回收所需的管理关系仍然有效。

Case 1：
当前为 idleproc 或 initproc 时，触发明确内核错误，不进入普通退出流程。

Case 2：
没有用户 mm 时，不处理用户地址空间，其他退出语义保持成立。

Case 3：
mm 仍被共享时，只减少当前进程的一份引用，其他共享者的数据及映射不受破坏。

Case 4：
最后引用释放时，相关用户页、页表及 mm 完整回收，没有重复释放或继续使用已释放页表。

Case 5：
父进程处于睡眠且等待 WT_CHILD 时，能够在退出状态完整建立后被唤醒。

Case 6：
当前还有子进程时，全部子进程被 initproc 收养，包括尚未回收的僵尸。兄弟关系、initproc 原子链及进程总数保持一致；必要时唤醒等待子进程的 initproc。

Requirements：
退出状态、关系更新和唤醒不能暴露半完成状态。
资源清理不应使整个过程长期关闭中断。
从僵尸发布到切出 CPU 之间，不得使当前 PCB 或内核栈被提前回收。
不提前执行 do_wait 的最终回收职责。
退出后进入调度，异常恢复到退出调用之后时应触发内核错误。

do_yield

Pre-Condition：
current 正常运行，系统存在后续调度检查点。

Post-Condition：
need_resched 为真，返回 0。
当前进程仍为 PROC_RUNNABLE，其他资源及关系不变。

Case 1：
原来没有请求时，登记请求。

Case 2：
已有请求时，保持请求，不重复计数。

Requirements：
不将进程置为睡眠或僵尸。
不保证一定运行其他进程，只有自身可运行时允许再次选中自身。
请求应能在既有检查点实际触发调度。

do_kill

Pre-Condition：
PID 查找和等待机制可用。
目标在查找与更新期间不会被回收。

Post-Condition：
成功时增加 PF_EXITING，保留其他 flags，返回 0。
目标在安全检查点完成实际退出。
本函数不直接建立僵尸状态或释放目标资源。
失败时不产生状态和资源副作用。

Case 1：
PID 非法时返回 -E_INVAL，不调用 find_proc。

Case 2：
PID 合法但目标不存在时返回 -E_BAD_PROC。

Case 3：
目标受保护、已经收到请求或已成为僵尸时，返回 -E_INVAL，不重复唤醒。

Case 4：
目标可运行时，登记请求，不替目标执行退出。

Case 5：
目标处于可中断睡眠时，登记请求并唤醒。

Case 6：
目标处于不可中断睡眠时，只登记请求，不强行唤醒。

Case 7：
当前普通进程终止自身时，允许登记请求并返回，由安全检查点执行退出。

Requirements：
查找、标志更新和条件唤醒保持一致性。
不修改 exit_code 来冒充退出完成。
不承诺立即退出，但不能因缺少正常调度请求而使自旋用户进程永远无法处理终止请求。

协作与验收要求

调度协作：
存在自旋用户子进程时，父进程仍能重新获得 CPU，并完成 kill 和 wait。
时钟请求通过既有安全检查点处理，不破坏内核临界区。

资源回收：
用户进程全部回收后，检查进程数量、父子及链表关系和内存资源是否符合运行前后的预期。
正确处理内核堆缓存，不把缓存当泄漏，也不能把泄漏解释成缓存。
检查通过后才输出“init check memory pass.”。

工程验证：
实际工程编译、链接成功，相关函数没有重复定义。
验证正常执行、系统调用、fork、wait、退出、yield 和 kill。
验证非法 PID、合法未占用 PID、重复请求、自身终止、受保护目标及两类等待状态。
运行 exit、spin、forktest 等真实用户程序，确认退出后内核继续正常运行。
最后运行原有 make grade，报告实际分数和未通过项，不修改评分条件或补造成功输出。
```

#### 实现迭代过程

本模块的实现经历了 3 次迭代，过程如下：

---

### 第一次迭代

遇到的问题：

- 问题1：初版提示词规定查无进程统一返回 -E_BAD_PROC，没有区分非法 PID。现有评分要求 do_kill(-1) 返回 -E_INVAL，出现接口语义冲突。
- 问题2：退出涉及地址空间释放、僵尸状态和等待回收，若职责不明确，可能提前释放当前内核栈、PCB，或使父进程无法找到僵尸子进程。

问题解决策略：

- 针对问题1：在 [RELY] 和 [SPECIFICATION] 中分别规定：非法 PID 返回 -E_INVAL；合法但未占用的 PID 返回 -E_BAD_PROC，并增加边界验收用例。
- 针对问题2：明确 do_exit 只完成退出阶段，保留 PCB、内核栈和等待回收所需关系；最终销毁由 do_wait 完成。

### 第二次迭代

遇到的问题：

- 问题1：独立测试通过后，实际工程仍出现重复定义和缺失接口，说明局部验证不足以证明完整生命周期可运行。
- 问题2：用户程序能够打印 hello pass，但退出时发生内核存储异常。定位发现，陷阱返回代码没有正确准备下一次用户态陷阱所需的 sscratch，内核栈切换协议不完整。

问题解决策略：

- 针对问题1：增加实际工程编译、链接要求，并要求保留已有初始化、调度和内存管理接口，不能仅以替代依赖的测试作为完成依据。
- 针对问题2：在 [RELY] 中说明用户态陷阱入栈与返回必须配套；在验收要求中增加“用户程序退出后内核仍能正常运行”，不能只检查程序是否输出一次信息。

### 第三次迭代

遇到的问题：

- 问题1：make grade 得分74/130，多数失败项提示缺少 init check memory pass。init_main 没有完成退出后的资源回收检查，不能直接添加成功打印。
- 问题2：spin 测试中，自旋子进程持续占用 CPU，父进程无法继续执行 kill 和 wait。原因是时钟中断只计数，没有提出重调度请求。
- 问题3：SLOB 会缓存已经空闲的堆页面，直接比较物理空闲页数可能将缓存误判为资源泄漏。

问题解决策略：

- 针对问题1：在 [GUARANTEE] 和验收要求中补充 init_main 的真实资源检查，只有内存和进程关系断言通过后，才能输出检查成功。
- 针对问题2：在 [RELY] 中明确时钟中断、调度请求和用户态返回检查点的协作关系；增加“自旋子进程不能永久阻止父进程运行”的可验证场景。
- 针对问题3：要求区分内核堆缓存与真实泄漏，资源比较必须采用一致口径，不得使用固定补偿值或忽略差异。

最终结果：

经过3次迭代，该模块最终：

- ✅ 实际工程编译、链接通过。
- ✅ 独立测试覆盖 PID 边界、条件唤醒、共享 mm、孤儿收养及异常退出路径。
- ✅ exit、spin、forktest 等真实用户测试通过。
- ✅ 原评分脚本未修改，make grade 最终达到130/130。

关键改进点总结：

1. 区分非法参数与合法目标不存在的错误码。
2. 明确退出与最终回收的职责边界。
3. 补充时钟、陷阱返回检查点与延迟请求的协作约定。
4. 将资源回收成功输出与真实断言绑定。
5. 明确内核堆缓存的统计影响，避免误判泄漏。

### 练习：[练习标题]

**负责人：** [学号-姓名]

[按照练习的具体要求进行解答]

---

### Challenge：[说明该用户程序是何时被预先加载到内存中的？与我们常用操作系统的加载有何区别，原因是什么？]

**负责人：** [2512832-薛钧]

[本实验的用户程序（默认是 hello）在编译链接阶段被做成二进制数据，嵌入内核镜像；内核镜像启动时进入内存，所以此时程序的 ELF 数据已经随内核驻留在内存中，但还没有成为某个用户进程的地址空间。随后 init_main 创建运行 user_main 的线程，user_main 调用 kernel_execve，最终由 load_icode 解析内存中的 ELF，为用户进程建立页表，复制代码和数据，分配用户栈，设置入口地址，再进入用户态执行。与常见操作系统相比，区别在于程序的来源和装载方式：这里的 ELF 已嵌在内核镜像中，load_icode 会为程序段逐页分配并复制内容；常见操作系统通常在执行程序时通过文件系统找到可执行文件，并可利用文件映射与缺页处理，按需要把页面调入内存。实验这样设计，是为了在尚未依赖完整文件系统和按需调页机制时，先实现并验证用户进程的创建与运行。]

---

## 五、测试与验证

<!-- 根据该实验的具体情况，提供完整的测试运行截图，应包含：
- 编译及运行成功的输出（make qemu），可能有多个
- 测试通过的结果（make grade），只有一个
-->

**测试截图：**

**1.make qemu**

![测试结果截图](./images/makegrade.png)

**2.make grade**

![测试结果截图](./images/makeqemu.png)

**3.gdb调试**

（1）终端1

![测试结果截图](./images/1.0.jpg)

（2）终端2

![测试结果截图](./images/2.1.jpg)

![测试结果截图](./images/2.2.jpg)

![测试结果截图](./images/2.3.jpg)

![测试结果截图](./images/2.4.jpg)

![测试结果截图](./images/2.5.jpg)

![测试结果截图](./images/2.6.jpg)

![测试结果截图](./images/2.7.jpg)

（3）终端3

![测试结果截图](./images/3.1.jpg)

![测试结果截图](./images/3.2.jpg)

![测试结果截图](./images/3.3.jpg)

![测试结果截图](./images/3.4.jpg)

![测试结果截图](./images/3.5.jpg)

---

## 六、实验总结与收获

### 对操作系统的理解

1. 列出你们认为本实验中重要的知识点，以及与对应的 OS 原理中的知识点，并简要说明二者的含义、关系和差异

| Lab 5 中的实现                          | 对应的 OS 原理   | 含义、关系与差异                                                                           |
| ----------------------------------- | ----------- | ---------------------------------------------------------------------------------- |
| 用户态 `ecall`、异常处理和系统调用分发             | 系统调用与特权级隔离  | 用户程序不能直接执行内核操作，需通过受控入口请求服务。本实验用寄存器传递调用号和参数，再由内核分发；真实系统还需要处理更多调用类型、安全检查和并发情况。       |
| `load_icode` 装载 ELF、建立用户栈和页表        | 程序装载与虚拟地址空间 | 内核为程序准备代码、数据、栈及执行入口，进程才能进入用户态。本实验的程序预先嵌入内核镜像，运行时装入进程地址空间；常见操作系统通常从文件系统取得可执行文件。     |
| `do_fork`、`copy_mm`、`copy_range`    | 进程创建与地址空间复制 | 子进程继承父进程的执行现场，但普通 `fork` 后拥有独立的用户内存副本。本实验直接复制页面；实际系统常用写时复制来推迟复制开销。                 |
| `schedule`、`proc_run`、`yield` 与时钟中断 | 进程调度与上下文切换  | 调度器选择可运行进程，上下文切换保存和恢复执行状态。`yield` 是主动提出调度请求；时钟中断则使持续运行的进程也有机会让出 CPU。本实验采用较简单的调度方式。 |
| `do_exit`、`do_wait` 和僵尸态            | 进程生命周期与资源回收 | 进程退出时记录退出码、释放地址空间，但保留供父进程查询的必要信息；父进程 `wait` 后才最终回收 PCB 和内核栈。这说明“停止执行”和“完全回收”是两个阶段。 |

2. 列出你们认为 OS 原理中很重要、但在本实验中没有对应上的知识点

按需分页与写时复制： 本实验基本路径在装载和 fork 时直接分配、复制页面；通过缺页异常按需装入或复制页面属于更进一步的内存管理机制。
文件系统与磁盘上的程序装载： 本实验将用户程序嵌入内核镜像，没有实现从文件系统查找并读取可执行文件的完整流程。
多核并发与复杂调度策略： 本实验主要验证基本的进程状态、调度和切换，没有覆盖多核负载均衡、复杂优先级策略等问题。

### AI 协作开发的经验

给 AI 的任务描述需要同时说明目标、现有接口、修改边界和验收标准。例如系统调用模块不能只要求“补齐 sys_pgdir”，还要确认它调用的 print_pgdir 是否有实际定义。
