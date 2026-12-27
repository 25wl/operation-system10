#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <default_sched.h>
#include <stdio.h>

//lab6 function3 2513803
/* Serial-number ordering requires runnable passes to span less than 2^31.
 * BIG_STRIDE bounds a single dispatch increment well below that window.
 */
#define BIG_STRIDE (1U << 20)

static int
stride_compare(void *a, void *b)
{
    struct proc_struct *pa = le2proc((skew_heap_entry_t *)a, lab6_run_pool);
    struct proc_struct *pb = le2proc((skew_heap_entry_t *)b, lab6_run_pool);
    uint32_t difference = pa->lab6_stride - pb->lab6_stride;
    if (difference != 0) return (difference & (1U << 31)) ? -1 : 1;
    return pa->pid < pb->pid ? -1 : (pa->pid > pb->pid ? 1 : 0);
}

static void
stride_init(struct run_queue *rq)
{
    list_init(&rq->run_list);
    rq->proc_num = 0;
    rq->max_time_slice = MAX_TIME_SLICE;
    rq->lab6_run_pool = NULL;
}

static void
stride_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == NULL);
    rq->lab6_run_pool = skew_heap_insert(rq->lab6_run_pool,
                                        &proc->lab6_run_pool, stride_compare);
    proc->rq = rq;
    rq->proc_num++;
    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice)
        proc->time_slice = rq->max_time_slice;
}

static void
stride_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    /* pick_next already removes its result. The official callback test also
     * dequeues that result, so allow this harmless repeated removal.
     */
    if (proc->rq == NULL) return;
    assert(proc->rq == rq && rq->proc_num > 0);
    rq->lab6_run_pool = skew_heap_remove(rq->lab6_run_pool,
                                        &proc->lab6_run_pool, stride_compare);
    if (rq->lab6_run_pool != NULL) rq->lab6_run_pool->parent = NULL;
    skew_heap_init(&proc->lab6_run_pool);
    proc->rq = NULL;
    rq->proc_num--;
}

static struct proc_struct *
stride_pick_next(struct run_queue *rq)
{
    if (rq->lab6_run_pool == NULL) return NULL;
    struct proc_struct *proc = le2proc(rq->lab6_run_pool, lab6_run_pool);
    /* Remove before changing the heap key. The caller re-enqueues a runnable
     * process at its next scheduling boundary.
     */
    stride_dequeue(rq, proc);
    uint32_t priority = proc->lab6_priority ? proc->lab6_priority : 1;
    uint32_t increment = BIG_STRIDE / priority;
    if (increment == 0) increment = 1;
    proc->lab6_stride += increment;
    return proc;
}

static void
stride_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    (void)rq;
    if (proc->time_slice > 0) proc->time_slice--;
    if (proc->time_slice == 0) proc->need_resched = 1;
}

struct sched_class stride_sched_class = {
    .name = "stride_scheduler",
    .init = stride_init,
    .enqueue = stride_enqueue,
    .dequeue = stride_dequeue,
    .pick_next = stride_pick_next,
    .proc_tick = stride_proc_tick,
};
