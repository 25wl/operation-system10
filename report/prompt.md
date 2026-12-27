### 功能模块：调度器框架准备、代码更新与理解

**负责人：** 2512832-薛钧

```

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

### 功能模块：Round Robin 调度算法

**负责人：** 2512973-王璐璐

```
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

### 功能模块：Stride Scheduling 调度算法

**负责人：** 2513803-钱承瑞

```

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
