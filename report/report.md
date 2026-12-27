# 实验报告

## 实验基本信息

| 项目       | 内容                                 |
| -------- | ---------------------------------- |
| **实验名称** | Lab 6: 进程调度                        |
| **小组成员** | 2512973-王璐璐，2512832-薛钧，2513803-钱承瑞 |
| **完成日期** | 2026-12-27                         |

### 小组分工

练习如何分工？

| 成员          | 负责的练习/模块   |
| ----------- | ---------- |
| 2512973-王璐璐 | 功能模块二      |
| 2512832-薛钧  | 功能模块一      |
| 2513803-钱承瑞 | 功能模块三及扩展练习 |

实验报告如何分工？

| 成员          | 负责的版块                |
| ----------- | -------------------- |
| 2512973-王璐璐 | 实验整体逻辑分析，功能模块二及测试与验证 |
| 2512832-薛钧  | 功能模块一及实验收获与总结        |
| 2513803-钱承瑞 | 功能模块三及扩展练习           |

---

## 一、实验目的

<!-- 说明本次实验的主要目标和预期成果 -->

本实验的主要目的是：

- 理解操作系统的调度管理机制
- 熟悉 ucore 的系统调度器框架，实现缺省的Round-Robin 调度算法
- 基于调度器框架实现一个(Stride Scheduling)调度算法来替换缺省的调度算法

---

## 二、实验环境

你们使用的 AI 工具

| 成员          | AI 编程工具         | 底层模型           | 备注  |
| ----------- | --------------- | -------------- | --- |
| 2512973-王璐璐 | vs code的codex插件 | gpt-6.2sol-中   |     |
| 2512832-薛钧  | vs code的codex插件 | gpt-6.3astra-中 |     |
| 2513803-钱承瑞 | cherry studio   | gpt-6.3astra-中 |     |

**说明：**

- **AI 编程工具**：指具体使用的终端工具、编辑器插件、桌面应用或浏览器界面
- **底层模型**：指该工具使用的大语言模型及版本

---

## 三、实验整体逻辑分析

### 2.1 本章节的逻辑主线

本章围绕 ucore 的进程调度展开，主要解决多个可运行进程如何共享 CPU 的问题。前序实验为进程的创建和运行提供了内存管理与进程管理基础，本实验进一步通过运行队列管理等待执行的进程，以时钟中断驱动时间片更新，并由调度器选择下一个运行的进程。

本章的重点是理解通用调度流程与具体调度策略如何衔接。调度框架通过统一接口完成入队、出队、选择进程和处理时钟节拍，具体策略决定“下一次让谁运行”。Round Robin 按队列顺序让进程轮流运行，Stride 则根据优先级按比例分配 CPU 时间。通过在同一框架中切换两种算法，可以看出统一接口如何支持不同的调度策略。

### 2.2 功能的逐步实现

1．补齐前序实验代码。先恢复 Lab 2 至 Lab 5 中本实验依赖的内存管理、中断处理和进程管理代码，为进程创建、时钟中断和上下文切换提供基础。

2．准备调度器框架。更新 alloc_proc()，初始化新进程的队列归属、链表和斜堆节点、时间片及优先级等字段。更新 interrupt_handler()，把时钟节拍交给当前调度类处理。这一步让后续两种算法都有可用的进程状态和时钟驱动。

3．实现 Round Robin 调度。先用双向链表组织可运行进程，按队尾入队、队首选择的顺序实现轮转。进程的时间片耗尽时设置 need_resched，由通用框架在适当时机重新调度。RR 的选择规则简单，适合先用来理解从时钟中断到进程切换的完整流程。

4．实现并切换到 Stride 调度。在已有框架上，用斜堆选出 stride 最小的进程，并按其优先级更新 stride。在 sched_init() 中选择 Stride 调度类后，可用 priority.c 检查不同优先级进程获得的 CPU 时间是否大致符合优先级比例。这一步把实验从按顺序轮转推进到按权重分配 CPU 时间。

---

## 四、实验内容与实现

<!-- 
说明：本部分按照 exercises 文档中的练习顺序组织
每个功能模块或者练习中可能包含多项任务，请根据实际情况调整
-->

### 功能模块：调度器框架准备、代码更新与理解

**负责人：** 2512832-薛钧

#### 模块功能描述

**需要实现/修改的函数：**

```c
// 列出本模块涉及的所有函数签名
// kern/process/proc.c
static struct proc_struct *alloc_proc(void);

// kern/trap/trap.c
void interrupt_handler(struct trapframe *tf);
```

**功能说明：**

[本模块为 Lab 6 调度器提供基础支持。alloc_proc() 在创建进程控制块时初始化调度相关字段，包括运行队列指针、运行队列链表节点、时间片、Stride 调度堆节点、步长和优先级，使新进程具备后续参与调度的基本状态。

interrupt_handler() 在处理时钟中断时设置下一次时钟事件、更新系统时钟计数，并在当前进程存在时调用 sched_class_proc_tick(current)。调度器再把 tick 交给当前调度类处理，从而将中断处理与具体调度策略分开。

本模块负责准备进程调度字段，并连接时钟中断与调度器框架；RR 和 Stride 的具体调度算法由后续模块实现。]

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

```markdown

[PROMPT]
请在 `D:\develop\os\RISCV\lab6\lab6_new` 中完成 Lab 6 练习的“功能模块一”。

开始前先阅读 Lab 6 指导书中练习要求及调度器框架相关内容，并检查当前代码中的结构体、函数声明和已有实现。重点完成以下两项：

1. 在 `kern/process/proc.c` 中实现或更新 `alloc_proc()`，补充 Lab 6 调度相关字段的初始化。
2. 在 `kern/trap/trap.c` 中实现或更新 `interrupt_handler()`，让时钟中断通过调度器接口处理当前进程的时间片。


[RELY]
实现前核对以下内容，并以当前仓库中的定义为准：

- `kern/process/proc.h` 中 `proc_struct` 的 Lab 6 字段：`rq`、`run_link`、`time_slice`、`lab6_run_pool`、`lab6_stride`、`lab6_priority`。
- `kern/schedule/sched.h` 中 `run_queue` 和 `sched_class` 的定义。
- `kern/schedule/sched.c` 中 `sched_class_proc_tick()` 的实现及调度类分发方式。
- `kern/trap/trap.c` 中现有时钟中断处理逻辑，以及 `clock_set_next_event()`、`ticks` 和 `current` 的定义。
- `kern/process/proc.c` 中 `lab6_set_priority()` 对进程优先级的约定。
- Lab 6 指导书对功能模块一的具体要求。

不要直接照搬其他版本 uCore 的结构体字段或实现；若指导书、当前代码和外部资料不一致，以本仓库代码和本次指导书为准。

[SPECIFICATION]
一、`alloc_proc()`：

1. 保留已有的 PCB 分配逻辑及前序实验字段初始化，不删除或改变已有字段的语义。
2. 初始化全部 Lab 6 调度字段：
- `rq` 设为表示“尚未加入运行队列”的初始状态；
- 初始化 `run_link`；
- 将 `time_slice` 设为合适的初始值；
- 使用仓库已有的斜堆初始化接口初始化 `lab6_run_pool`；
- 初始化 `lab6_stride`；
- 按当前仓库的优先级约定初始化 `lab6_priority`。
3. 只初始化进程字段，不在 `alloc_proc()` 中把进程加入运行队列，也不调用调度器的入队接口。
4. 检查 `alloc_proc()` 的声明、定义位置和调用关系，避免重复定义或遗漏必要头文件。

二、`interrupt_handler()`：

1. 保留原有中断原因判断和非时钟中断处理行为。
2. 在 `IRQ_S_TIMER` 分支中继续设置下一次时钟事件并更新 `ticks`。
3. 当 `current != NULL` 时，通过 `sched_class_proc_tick(current)` 通知当前调度类发生了一次时钟 tick。
4. 不在中断处理函数中直接实现 RR 或 Stride 的时间片规则，也不直接修改调度队列。
5. 不要无条件将当前进程设为需要重新调度；是否需要重新调度由 `sched_class_proc_tick()` 和当前调度类决定。
6. 保留原有测试输出、调试行为及其他必要的时钟中断逻辑。


[GUARANTEE]
- 仅修改完成模块一所必需的代码，预期修改范围为 `kern/process/proc.c` 和 `kern/trap/trap.c`。
- 不实现模块二的 RR 调度策略，也不实现模块三的 Stride 调度策略。
- 不改动进程创建、唤醒、入队、出队等其他流程，除非编译或接口检查证明模块一必须做最小范围的配套调整；如有调整，必须说明原因。
- 保留现有 `lab6 function1-1` 和 `lab6 function1-2` 标记；若课程要求替换 `YOUR CODE` 占位文字，按要求替换对应占位文字，不删除功能标记。
- 完成后检查改动差异，并运行仓库中适用的构建或测试命令。报告实际执行的命令和结果；如果某项测试因后续模块尚未完成而失败，说明具体失败位置，不要把它描述成模块一已验证通过。
- 最终说明修改了哪些函数、每个函数做了什么、验证结果



```

#### 实现迭代过程

**最终结果：**

经过 [1] 次迭代，该模块最终：

- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期

#### 模块问题解答

**1.解释 struct sched_class 中每个函数指针的作用和调用时机，并分析为什么需要使用函数指针组织这些调度接口，而不是直接实现固定的调度函数**

struct sched_class 用一组函数指针定义调度策略需要提供的操作：

- init：初始化运行队列。
- enqueue：将可运行进程加入运行队列。
- dequeue：将进程从运行队列移除。
- pick_next：从运行队列中选择下一个运行的进程。
- proc_tick：处理一次时钟 tick，例如更新进程时间片、设置重调度标志。
  调度器通过这些接口调用当前选中的调度策略。这样 RR 和 Stride 可以各自提供不同的函数实现，而 schedule()、唤醒进程和时钟中断等通用流程不必绑定某一种算法。更换策略时，主要是换一组回调函数。

**2.比较 lab5 和 lab6 中 struct run_queue 的差异，说明为什么 lab6 的运行队列需要同时支持链表和斜堆两种数据结构**

Lab 5 的 sched.h 没有定义统一的 run_queue 结构；Lab 5 的 schedule() 直接遍历全局进程链表 proc_list，查找状态为 PROC_RUNNABLE 的进程。
Lab 6 的 struct run_queue 包含：run_list：供基于链表的调度策略使用。proc_num：记录队列中的进程数。max_time_slice：记录时间片上限。lab6_run_pool：供 Stride 调度使用的斜堆根节点。
Lab 6 同时保留链表和斜堆，是因为不同调度策略需要不同的数据结构：RR 可以按队列顺序轮转，Stride 则需要按 stride 值快速选择合适的进程。统一的 run_queue 让两种策略能共用调度器框架。

**3.分析 sched_init()、wakeup_proc() 和 schedule() 在 lab6 中的实现变化，说明这些函数如何与具体的调度算法解耦**

- sched_init()：Lab 6 中设置当前调度类为 default_sched_class，设置全局运行队列及最大时间片，再调用调度类的 init() 初始化队列。
- wakeup_proc()：进程从睡眠等状态变为可运行时，更新进程状态和等待标志；如果唤醒的进程不是当前进程，再通过调度类的 enqueue() 放入运行队列。
- schedule()：通用调度流程应清除当前进程的 need_resched，通过调度类的 dequeue() 和 pick_next() 等接口完成队列维护与下一个进程选择，然后在目标进程不同时调用 proc_run() 切换进程。
  这些函数处理“何时调度、如何调用调度器接口”；具体选择规则由调度类实现。

**4.描述从内核启动到调度器初始化完成的完整流程，并分析 default_sched_class 如何与调度器框架建立关联**

内核启动时，kern_init() 先初始化内存管理、陷阱处理和虚拟内存，再调用 sched_init()，之后调用 proc_init() 初始化进程，最后初始化时钟并开启中断。kern/schedule/sched.c 中，sched_init() 将 sched_class 指向 default_sched_class，设置运行队列和最大时间片，再执行sched_class->init(rq)
因此，default_sched_class 提供了默认策略的一组操作函数，调度框架通过它建立当前运行队列和策略之间的联系。Stride 调度类也遵循同一接口形式。

**5.绘制完整的进程调度流程图，包括时钟中断触发、proc_tick 被调用、schedule() 执行以及调度类各接口的调用顺序，并解释 need_resched 标志在调度过程中的作用**

![流程图](./images/liuchengtu.png)

时钟中断到来后，interrupt_handler() 设置下一次时钟事件、更新 ticks，并调用 sched_class_proc_tick(current)。如果当前运行的是普通进程，该接口会调用当前调度类的 proc_tick()；RR 和 Stride 的实现都会递减时间片，时间片耗尽时设置 need_resched。如果当前是 idleproc，调度框架直接设置重调度标志。

陷阱处理返回路径只有在从用户态返回时才检查 need_resched。标志置位后调用 schedule()：先清除标志；如果当前进程仍可运行，就把它重新加入运行队列；然后由调度类选择并移除下一个进程。若队列为空，则选择 idleproc。选中的进程与当前进程不同时，调用 proc_run() 完成切换。

need_resched 表示当前进程需要让出 CPU。调度类负责判断何时需要重调度，陷阱返回路径负责检查标志，schedule() 负责选进程，proc_run() 负责切换进程。这样就把时间片策略与通用进程切换流程分开了。

**6.分析添加新的调度算法（如 Stride）时需要修改哪些代码，并说明当前的框架设计为什么便于切换调度算法**

新算法需要提供符合 struct sched_class 接口的一组函数，例如初始化、入队、出队、选取进程和处理 tick；随后将算法声明并接入调度器选择机制。算法也可以使用自己的队列数据结构，例如 Stride 使用 lab6_run_pool 斜堆。

当前框架把调度算法封装在调度类中，因此通用调度流程可以继续复用。添加新算法通常不需要重写时钟中断和进程切换的底层流程。

### 功能模块：Round Robin 调度算法

**负责人：** 2512973-王璐璐

#### 模块功能描述

**需要实现/修改的函数：**

```c
static void RR_init(struct run_queue *rq);
static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *RR_pick_next(struct run_queue *rq);
static void RR_proc_tick(struct run_queue *rq, struct proc_struct *proc);
```

**功能说明：**

- **在系统中的作用**：实现 Round Robin（RR）时间片轮转调度，让多个可运行进程按入队顺序轮流使用 CPU。
- **主要场景**：初始化运行队列，处理进程入队、出队和队首选择。队列为空时返回 NULL，空闲进程不入队，时间片耗尽时设置 need_resched。
- **与其他模块的交互关系**：功能模块一初始化进程的调度字段，并将时钟节拍交给调度框架。RR 通过 default_sched_class 提供调度接口，通用调度框架根据 RR 选出的进程完成实际切换。

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

```markdown
[PROMPT]

任务：实现 Lab 6 功能模块二，在 kern/schedule/default_sched.c 中补全 //lab6 function2 YOUR CODE 标记处的单核 Round Robin（RR）调度模块。实现运行队列初始化、进程入队和出队、下一进程选择及时钟节拍处理，并通过 default_sched_class 接入通用调度框架。

操作要求：在项目中直接修改实际文件。保留现有代码，修改范围限于上述标记处。实现前阅读 sched.h、sched.c、proc.h、list.h 和 tools/test_lab6.c，核对接口定义、调用顺序和测试要求。若功能模块一或其他模块尚未完成，说明具体依赖及其对验证的影响。

输出要求：完成后在实验环境中运行 make grade，记录实际执行结果和 RR 相关输出。若构建或测试受阻，说明发生错误的环节和原因。若实际运行了 QEMU，描述调度现象及其观察依据。

[RELY]

1．kern/schedule/sched.h 定义 MAX_TIME_SLICE，当前值为 5。struct run_queue 中与 RR 有关的字段为 list_entry_t run_list、unsigned int proc_num 和 int max_time_slice。struct sched_class 提供 name、init、enqueue、dequeue、pick_next 和 proc_tick。

2．kern/process/proc.h 中，struct proc_struct 与 RR 有关的字段为 struct run_queue *rq、list_entry_t run_link、int time_slice 和 volatile bool need_resched。新进程的 run_link 由进程初始化逻辑设为自环，rq 初始为 NULL。le2proc(le, run_link) 可从运行队列节点取得所属进程。idleproc 是框架使用的空闲进程。

3．libs/list.h 提供 list_init()、list_empty()、list_add_before()、list_del_init() 和 list_next()。run_list 是循环双向链表的哨兵，在哨兵前插入节点即为尾插。list_del_init() 摘除节点并将其恢复为自环。可以使用 assert() 检查队列状态。

4．kern/schedule/default_sched.h 声明 default_sched_class。sched.c 中的 sched_init() 选择并初始化该调度类。通用入队封装跳过 idleproc，时钟节拍封装直接将 idleproc 的 need_resched 置为 1。通用调度框架在调度时清除当前进程的 need_resched。

5．tools/test_lab6.c 要求调度类名称为 RR_scheduler。测试使用清零后的独立运行队列调用 init，并检查 max_time_slice 是否为 MAX_TIME_SLICE。测试中的模拟进程只初始化了相关链表节点和测试字段，入队接口须兼容该调用方式。

[GUARANTEE]

必须实现以下五个静态函数，签名与 struct sched_class 中的回调一致。

static void RR_init(struct run_queue *rq);
static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *RR_pick_next(struct run_queue *rq);
static void RR_proc_tick(struct run_queue *rq, struct proc_struct *proc);

同时定义具有外部链接的 struct sched_class default_sched_class，将五个函数绑定到对应回调。确有需要时可添加仅在本文件内使用的 static 辅助函数。

[SPECIFICATION]

共同约束

proc_num 必须等于 run_list 中的实际进程节点数。每个已入队进程的 rq 指向所属队列，其 run_link 在队列中只出现一次。成功出队后，进程的 rq 为 NULL，run_link 恢复为自环。

RR 按先进先出的顺序选择进程。通用框架负责在调度时将仍可运行的当前进程重新入队，并将选中的进程出队后运行。各回调沿用框架的单核调用约束，队列操作和节拍处理的时间复杂度均为 O(1)。

一、RR_init

Pre-Condition：rq 指向待初始化的运行队列，队列中没有需要保留的进程。

Post-Condition：run_list 为有效的空链表，proc_num 为 0，max_time_slice 为 MAX_TIME_SLICE。单独调用本函数也能得到可用的 RR 队列。

二、RR_enqueue

Pre-Condition：rq 已初始化，proc 有效，且 run_link 已初始化。进程是否可运行由通用调度框架判断，RR 回调检查队列归属和链表节点状态。

Post-Condition：成功入队后，进程位于队尾，原有进程的相对顺序保持不变，proc 的 rq 指向目标队列，proc_num 增加 1。

Case 1（剩余时间片有效）：当 time_slice 大于 0 且不超过 max_time_slice 时，保留剩余时间片。

Case 2（时间片耗尽或无效）：当 time_slice 小于等于 0 或超过 max_time_slice 时，将 time_slice 设为 max_time_slice。

Case 3（重复入队或已有队列归属）：当 run_link 已链接或 proc 的 rq 非 NULL 时，在修改状态前通过断言拒绝该调用，避免重复链接和计数错误。

Case 4（空闲进程）：直接传入 idleproc 时，保持队列和进程状态不变。

三、RR_dequeue

Pre-Condition：rq 已初始化，proc 有效。合法出队要求 proc 的 rq 指向目标队列、run_link 已链接且 proc_num 大于 0。在修改队列前使用断言检查这些条件，以拒绝从错误队列出队和重复出队。

Post-Condition：目标节点从队列中移除并恢复为自环，proc 的 rq 置为 NULL，proc_num 减少 1。其他进程的相对顺序保持不变，目标进程保留剩余时间片和重调度标记。移除最后一个进程后，队列恢复为空链表。

四、RR_pick_next

Pre-Condition：rq 已初始化，链表与计数状态一致。

Post-Condition：返回下一候选进程，队列和进程状态保持不变。

Case 1（队列为空）：返回 NULL，由通用调度框架决定是否运行 idleproc。

Case 2（队列非空）：返回哨兵之后第一个真实节点对应的进程。后续出队由框架通过 dequeue 完成。

五、RR_proc_tick

Pre-Condition：rq 已初始化，proc 有效。普通进程在运行前可以已经出队，因此处理其节拍时，proc 的 rq 可以为 NULL。

Post-Condition：按节拍更新时间片和重调度标记，队列结构、进程归属和计数保持不变。实际调度由通用框架完成。

Case 1（普通进程仍有时间片）：若 time_slice 为正，每个节拍减 1。减后仍大于 0 时，保留原有 need_resched。

Case 2（普通进程时间片耗尽）：若 time_slice 减到 0，或进入函数时已经小于等于 0，则将 time_slice 保持或归零，并将 need_resched 置为 1。

Case 3（空闲进程）：若直接传入 idleproc，仅将其 need_resched 置为 1。

六、default_sched_class

Post-Condition：定义名为 default_sched_class 的调度类对象，name 设为 RR_scheduler，init、enqueue、dequeue、pick_next 和 proc_tick 分别绑定对应的 RR 函数。

七、验证

Requirements：核对空队列返回 NULL、多个进程按入队顺序被选中、选择后队列保持原状、出队后可重新入队、有效剩余时间片得到保留，以及最后一个节拍触发 need_resched。记录 make grade 的实际结果。若其他实验模块缺失导致整套测试无法执行，说明具体阻塞项，并写明功能模块二已经验证的行为。
```

#### 实现迭代过程

本模块的实现经历了1 次迭代，过程如下：

**最终结果：**

经过 1 次迭代，该模块最终：

- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期

#### 模块问题解答

**1.lab5与lab6均存在但实现不同的函数比较与修改原因**

Lab 5 的 wakeup_proc() 将进程设为 PROC_RUNNABLE 并清除 wait_state，调度时通过扫描全局进程链表发现该进程。Lab 6 还会将被唤醒的非当前进程加入运行队列。接入 RR 后，如果只修改进程状态而没有入队，调度器就可能始终选不到这个已经唤醒的进程。

**2.描述你的提示词让 AI 生成的 RR 调度模块如何实现各项调度接口，解释关键链表操作和边界情况的处理方式**

RR_init() 初始化空队列，进程数置零，最大时间片设为 5 个时钟节拍。RR_enqueue() 用 list_add_before() 在哨兵前尾插，更新队列归属和计数。有效的剩余时间片会保留，耗尽或无效的时间片会重置。空闲进程跳过入队，重复入队由断言拦截。

RR_dequeue() 检查队列归属，用 list_del_init() 摘除节点并恢复自环，再清除进程的 rq 并减少计数。RR_pick_next() 只读取队首，空队列返回 NULL。RR_proc_tick() 每次将正时间片减 1，耗尽时置零并设置 need_resched。空闲进程只设置重调度标记。

**3.展示`make grade`的输出结果，并描述在 QEMU 中观察到的调度现象**

![测试结果截图](./images/makegrade.png)

QEMU 中观察到的核心现象是：内核启动即打印 `sched class: RR_scheduler`，`priority` 程序 fork 出 5 个优先级分别为 1～5 的子进程后，它们被 RR 调度器按 FIFO 顺序轮流运行——每个进程用满 5 个时钟节拍后 `time_slice` 归零、置 `need_resched`，在陷阱返回路径触发 `schedule()` 切到队首下一个进程；由于 RR 只做时间片轮转、完全不读 `lab6_priority`，这 5 个优先级不同的子进程获得的 CPU 时间均等，各自 `acc` 计数大致相同，最终父进程打印的 `sched result: 1 1 1 1 1`（约等于 1）说明 CPU 份额比例约为 1:1:1:1:1，而非优先级比例 1:2:3:4:5

**4.分析 Round Robin 调度算法的优缺点，并讨论时间片大小对系统性能的影响**

RR 实现简单，可运行进程依次获得 CPU，适合交互式负载。基础 RR 无法优先处理紧急任务，进程较多时也要等更久才能再次运行。时间片越短，进程通常越快获得下一次运行机会，但上下文切换更频繁，开销更高。时间片越长，切换开销越低，但短任务和交互任务可能等待更久。

**5.拓展思考如果要让 AI 生成支持优先级的 RR 调度器，你会如何修改提示词？当前生成的实现是否支持多核调度？如果不支持，提示词还需要增加哪些要求**

优先级 RR：在提示词中要求每个优先级使用独立的 FIFO 队列，优先选择最高优先级的非空队列，同级进程按时间片轮转。还应明确高优先级进程唤醒时是否立即抢占，以及如何通过老化机制避免低优先级进程长期得不到运行机会。

多核调度：当前实现面向单核，框架只有一个运行队列，关闭本地中断无法防止其他 CPU 同时修改队列。若扩展到多核，提示词应明确每核运行队列、队列锁、跨核唤醒和负载均衡规则，并要求迁移过程中同一进程只能属于一个队列、只能在一个 CPU 上运行。

### 功能模块：[Stride Scheduling 调度算法]

**负责人：** [2513803-钱承瑞]

#### 模块功能描述

**需要实现/修改的函数：**

```c
static int proc_stride_comp_f(void *a, void *b);
static void stride_init(struct run_queue *rq);
static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *stride_pick_next(struct run_queue *rq);
static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc);
```

**功能说明：**

Stride 调度算法根据每个可运行进程当前的 stride 值选择下一个进程。调度器优先选择 stride 较小的进程，运行一次后按照进程优先级增加该进程的 stride。优先级越高，每次运行后增加的 stride 越小，因此长期来看可以获得更多 CPU 时间。

本模块在系统中的作用，是通过 stride_sched_class 向通用调度框架提供 Stride 调度所需的初始化、入队、出队、选取进程和处理时钟节拍等操作。通用框架通过函数指针调用这些接口，不必直接了解 Stride 内部如何维护运行队列。

Stride 调度器使用斜堆保存可运行进程。进程的 lab6_run_pool 字段作为堆节点，lab6_stride 保存当前 stride，lab6_priority 保存调度优先级。运行队列的 lab6_run_pool 字段指向斜堆根节点，proc_num 记录队列中的进程数。

主要处理场景如下：

初始化运行队列，使斜堆为空，进程数量为零，并设置最大时间片。
新进程入队时，将其斜堆节点插入运行队列，维护所属队列和进程计数。
出队时，从斜堆移除目标进程，并同步清理进程的队列归属和节点状态。
选取进程时，选择 stride 最小的进程，将其从堆中移除并更新 stride。
进程优先级为零时使用有效的非零优先级，避免除零。
处理时钟节拍时递减当前进程的时间片；时间片耗尽后设置 need_resched，交由通用调度流程重新调度。
使用无符号模序比较处理 stride 数值回绕。该比较方式要求可运行进程的 stride 序列跨度小于 2^31。
本模块与其他模块的交互关系如下：

alloc_proc() 为新进程初始化调度所需的队列指针、链表节点、斜堆节点、时间片、stride 和优先级。
sched.h 中的 struct sched_class 定义调度器统一接口。
sched.h 中的 struct run_queue 保存运行队列数据。
proc.h 中的 struct proc_struct 保存每个进程的调度状态。
skew_heap.h 提供斜堆插入和删除操作。
时钟中断通过 sched_class_proc_tick(current) 将节拍交给当前调度类。
通用调度框架通过 stride_sched_class 调用 Stride 对应的函数。
当前工程的 sched_init() 仍默认选择 RR 调度类，schedule() 也仍依赖前序模块的实现。因此，本模块完成 Stride 调度类接口后，完整内核中的 Stride 运行仍需要调度框架和前序模块完成集成。

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

```markdown

[按照提示词模板，给出具体的提示词]
[PROMPT]

在现有 riscv64-ucore Lab6 工程中，实现练习功能模块三：
Stride Scheduling 调度算法。

请先阅读以下文件，确认当前工程中的调度类接口、进程字段、斜堆接口和官方测试：

- kern/schedule/default_sched_stride.c
- kern/schedule/sched.h
- kern/process/proc.h
- kern/process/proc.c
- libs/skew_heap.h
- Lab6 官方测试和评分脚本

在 `default_sched_stride.c` 的模块三占位处实现 Stride 调度类。
保持现有 `struct sched_class`、`struct run_queue` 和 `struct proc_struct`
字段布局不变，不修改 RR 调度器、官方测试或其他成员负责的模块。

[RELY]

工程提供以下接口和数据：

- `struct sched_class`：
  `init`、`enqueue`、`dequeue`、`pick_next`、`proc_tick`
- `struct run_queue`：
  `run_list`、`proc_num`、`max_time_slice`、`lab6_run_pool`
- `struct proc_struct`：
  `rq`、`run_link`、`time_slice`、`lab6_run_pool`、
  `lab6_stride`、`lab6_priority`、`need_resched`
- 斜堆接口：
  `skew_heap_init()`、`skew_heap_insert()`、`skew_heap_remove()`
- 进程转换宏：
  `le2proc()`
- 时间片上限：
  `MAX_TIME_SLICE`

斜堆比较函数只有在返回 `-1` 时才选择第一个节点，因此比较器必须符合该接口约定。

[GUARANTEE]

定义并导出：

```c
struct sched_class stride_sched_class;
```

#### 实现迭代过程

本模块经历了 **2 次实现调整**。调整基于代码审查和独立模型测试，不代表进行了两轮完整 QEMU 构建或官方评分。

##### 第一次迭代

如果设计的prompt生成代码后出现问题：

**遇到的问题：**

- 问题1：第一版尝试修改 RR 文件，超出了模块三范围。
- 问题2：第一版的 Stride 队列摘除和计数处理不够严谨，`pick_next()` 取出进程后，官方回调测试还会对该进程调用 `dequeue()`，可能造成重复堆删除或队列数量错误。
- 问题3：优先级较大时，整数除法可能得到零，使 stride 不增加。
- 问题4：使用饱和方式处理 `uint32_t` stride 溢出，会使到达上限的进程后续不再增加 stride，破坏长期公平性。

**问题解决策略：**

- 针对问题1：恢复 RR 文件，只保留 Stride 文件和进程调度字段初始化的修改。
- 针对问题2：通过进程的 `rq` 字段判断节点是否仍在队列中。`pick_next()` 摘除节点后减少队列计数并清除队列归属；随后重复调用 `dequeue()` 时安全返回。
- 针对问题3：priority 为零时按 1 处理；计算出的 stride 增量为零时将增量修正为 1。
- 针对问题4：使用无符号 32 位模序比较来处理回绕，避免把 stride 饱和在最大值。该方法要求当前可运行集合的 stride 序列跨度小于 `2^31`。

---

##### 第二次迭代

**最终结果：**
经过上述调整，模块最终实现：

- ✅ Stride 模型通过 30,000 次选择和重复回绕测试。
- ✅ 跨越 `0xffffffff` 的排序测试通过。
- ✅ priority 为零及极大 priority 边界测试通过。
- ✅ 独立模型中的 1:2 优先级运行比例约为 2:1。
- ⚠️ 完整 ucore 内核未构建或运行通过。当前 `schedule()` 仍有前序模块占位，当前运行环境也未能直接使用课程构建工具完成整机验证。
- ⚠️ Stride 调度类没有设为默认类；当前 `sched_init()` 仍默认选择 RR。
  **关键改进点总结：**
1. 将堆节点生命周期与 `proc->rq` 关联，防止重复入队、重复出队和队列计数错误。
2. 在选中进程时先从堆移除，再更新 stride，符合堆节点键值修改后的排序要求。
3. 对优先级零和整数除法产生零增量的情况设置安全下限。
4. 采用模序比较应对无符号 stride 回绕，同时记录其序列跨度前提。
5. 将 RR 恢复为原样，避免修改其他成员的正式调度模块。

### Challenge：实现其他基本调度算法

**负责人：** 2513803-钱承瑞

在 ucore 的调度框架下实现新算法几乎不需要改动时钟中断和进程切换等通用流程，只需仿照 `default_sched.c` 和 `default_sched_stride.c`，在 `struct sched_class` 的 `init/enqueue/dequeue/pick_next/proc_tick` 五个回调里填入新策略并注册一个新的调度类对象即可。FIFO 可直接复用 `run_list` 双向链表：入队用 `list_add_before` 尾插、`pick_next` 取队首，唯一区别是 `proc_tick` 不再递减 `time_slice`、也不置 `need_resched`，进程一直运行到主动让出 CPU（阻塞或退出），从而实现非抢占的"先来先服务"。SJF 则需要估计作业长度，可把预估的 CPU 突发时间存进进程的某个字段（例如复用 `lab6_priority` 或新增字段），`pick_next` 时在所有就绪进程中选出 burst 最小者——既可以用斜堆 `lab6_run_pool` 以 burst 为键维护最小堆（与 Stride 用 `lab6_stride` 作键的思路完全一致），也可以直接线性扫描 `run_list`；若让 `proc_tick` 递减剩余时间并在更短作业到达时置 `need_resched`，就能升级成可抢占的 SRTF。

定量分析的关键是在 `proc_struct` 中记录各进程的创建时间、首次被调度时间和结束时间，配合已有的 `gettime_msec()`，在用户程序里统计每个作业的周转时间、等待时间、响应时间并求平均，同时统计吞吐量和 CPU 利用率。可以设计几组有针对性的负载：一组是同批到达、burst 长度差异悬殊的纯 CPU 作业，用来验证 SJF 的平均等待时间/周转时间最小，而 FIFO 因长作业排在最前产生护航效应、平均等待时间显著变差；一组是短作业夹杂长作业、且短作业频繁到达，用来体现 RR 的响应时间优势以及 SJF 对长作业的饥饿问题；再加一组带 `yield` 或 I/O 的作业，观察不同策略对响应时间的影响。对同一组作业分别切换 FIFO、RR、SJF（及 SRTF、Stride），把打印出的指标整理成表格，即可定量看出各算法的差异。

从适用范围看，FIFO 实现最简单、上下文切换开销最小，适合批处理或作业较长且无优先级要求的场景，但短任务会被长任务长时间阻塞，平均等待时间长，不适合交互式系统；SJF（及 SRTF）对同批到达的作业能在平均等待时间/周转时间上达到最优，适合作业长度可预测或可统计的批处理系统，但它必须预先知道或估计 burst 长度，且长作业可能长期饥饿，实时性和公平性都较差；RR 通过时间片轮转保证公平和较短的响应时间，适合分时、交互式系统，但时间片越小上下文切换开销越大、吞吐量越低，对 CPU 密集作业的平均周转时间也不理想；优先级调度（含按优先级比例分配 CPU 的 Stride）适合需要区分任务重要性的系统，但低优先级任务容易饥饿，需要配合老化机制或权重公平设计来保证长期公平。

## 五、测试与验证

<!-- 根据该实验的具体情况，提供完整的测试运行截图，应包含：
- 编译及运行成功的输出（make qemu），可能有多个
- 测试通过的结果（make grade），只有一个
-->

**测试截图：**

![测试结果截图](./images/makeqemu.png)

![测试结果截图](./images/makegrade.png)

---

## 六、实验总结与收获

### 对操作系统的理解

1. 列出你们认为本实验中重要的知识点，以及与对应的 OS 原理中的知识点，并简要说明二者的含义、关系和差异
- 时间片轮转调度（RR）：实验中调度器把可运行进程放入运行队列，按队列顺序选择进程运行。时钟中断会减少当前进程的时间片，时间片耗尽后设置 need_resched，在合适的陷阱返回路径上触发重新调度。这体现了操作系统通过抢占式调度，让多个进程轮流使用 CPU。
- 调度类接口：调度器通过 sched_class 中的 init、enqueue、dequeue、pick_next 和 proc_tick 等函数指针调用具体策略。RR 和 Stride 分别实现这些接口，让调度框架与调度算法分开，便于替换和扩展。
- 运行队列与进程状态：可运行进程进入运行队列，被选中后从队列中取出；进程阻塞或退出时不应继续作为可运行进程参与调度。运行队列负责管理候选进程，proc_struct 中的状态、时间片和队列信息则记录进程当前的调度状态。
- Stride 调度：Stride 调度为进程维护 stride 值，每次选取 stride 较小的进程运行，并根据进程优先级增加其 stride。优先级较高的进程 stride 增量较小，因此长期获得更多 CPU 时间。这体现了基于优先级的比例公平调度思想。
- 空队列处理与进程切换：当没有可运行进程时，调度器选择 idleproc；若选出的进程与当前进程不同，则通过 proc_run() 执行切换。这保证 CPU 在没有普通进程可运行时仍有可执行的空闲进程。
2. 列出你们认为 OS 原理中很重要、但在本实验中没有对应上的知识点

本实验主要验证单处理器环境下的调度流程，没有深入实现多核处理器上的负载均衡与处理器亲和性，也没有实现多级反馈队列、实时调度、优先级反转处理等机制。这些内容需要进一步考虑多个 CPU、进程行为变化和实时性要求。

### AI 协作开发的经验

AI 适合帮助理解和整理，但最终结论仍需通过源码、构建结果和测试输出确认。
