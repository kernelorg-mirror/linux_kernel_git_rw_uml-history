/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include "linux/config.h"
#include "linux/kernel.h"
#include "linux/sched.h"
#include "linux/interrupt.h"
#include "linux/mm.h"
#include "linux/slab.h"
#include "linux/utsname.h"
#include "linux/fs.h"
#include "linux/utime.h"
#include "linux/smp_lock.h"
#include "linux/module.h"
#include "linux/init.h"
#include "linux/capability.h"
#include "asm/unistd.h"
#include "asm/mman.h"
#include "asm/segment.h"
#include "asm/stat.h"
#include "asm/pgtable.h"
#include "asm/processor.h"
#include "asm/pgalloc.h"
#include "asm/spinlock.h"
#include "asm/uaccess.h"
#include "asm/user.h"
#include "user_util.h"
#include "kern_util.h"
#include "kern.h"
#include "signal_kern.h"
#include "signal_user.h"
#include "init.h"
#include "irq_user.h"
#include "tlb.h"

struct cpu_task cpu_tasks[NR_CPUS] = { [0 ... NR_CPUS - 1] = { -1, NULL } };

static struct task_struct *get_task(int pid, int require)
{
	struct task_struct *task, *ret;

	ret = NULL;
	read_lock(&tasklist_lock);
	for_each_task(task){
		if(task->pid == pid){
			ret = task;
			break;
		}
	}
	read_unlock(&tasklist_lock);
	if(require && (ret == NULL)) panic("get_task couldn't find a task\n");
	return(ret);
}

int external_pid(void *t)
{
	struct task_struct *task = t ? t : current;

	return(task->thread.extern_pid);
}

int pid_to_processor_id(int pid)
{
	int i;

	for(i = 0; i < smp_num_cpus; i++){
		if(cpu_tasks[i].pid == pid) return(i);
	}
	return(-1);
}

void free_stack(unsigned long stack)
{
	free_page(stack);
}

void set_init_pid(int pid)
{
	init_task.thread.extern_pid = pid;
	if(pipe(init_task.thread.switch_pipe) < 0)
		panic("Can't create switch pipe for init_task");
}

int set_user_mode(void *t, int restore_regs, int protect_mem)
{
	struct task_struct *task;

	task = t ? t : current;
	if(task->thread.tracing) return(1);
	task->thread.request.op = OP_TRACE_ON;
	task->thread.request.u.tracing.restore_regs = restore_regs;
	if(protect_mem) protect_kernel_mem(1);
	usr1_pid(getpid());
	return(0);
}

void set_tracing(void *task, int tracing)
{
	((struct task_struct *) task)->thread.tracing = tracing;
}

int is_tracing(void *t)
{
	return (((struct task_struct *) t)->thread.tracing);
}

extern void schedule_tail(struct task_struct *prev);

static int new_thread_proc(void *t)
{
	struct task_struct *task;
	int (*fn)(void *), pid;
	void *arg;

	task = t;
	trace_myself();
	init_new_thread(NULL, NULL);
	pid = getpid();
	fn = task->thread.request.u.thread.proc;
	arg = task->thread.request.u.thread.arg;
	task->thread.extern_pid = pid;

	suspend_new_thread(task->thread.switch_pipe[0]);

	set_cmdline("(kernel thread)");
	force_flush_all();
	if(current->thread.prev_sched != NULL)
		schedule_tail(current->thread.prev_sched);
	current->thread.prev_sched = NULL;
	(*fn)(arg);
	do_exit(0);
	return(0);
}

unsigned long alloc_stack(void)
{
	unsigned long page;

	if((page = __get_free_page(GFP_KERNEL)) == 0)
		panic("Couldn't allocate new stack");
	stack_protections(page);
	return(page);
}

extern int inited_cpus;

static int start_kernel_thread(struct task_struct *task, int (*fn)(void *),
			       void *arg, int cpu)
{
	int extern_pid;
	unsigned long sp;

	sp = ((unsigned long) task) + 4 * PAGE_SIZE - sizeof(void *);
	task->thread.request.u.thread.proc = fn;
	task->thread.request.u.thread.arg = arg;
	task->thread.extern_pid = -1;
	extern_pid = clone_and_wait(new_thread_proc, task, (void *) sp, 
				    CLONE_FILES | SIGCHLD);
	if(task->thread.extern_pid == -1) 
		tracer_panic("task didn't set its pid");
	atomic_inc(&init_mm.mm_count);
	task->mm = &init_mm;
	task->active_mm = &init_mm;
#ifdef CONFIG_SMP
	if(cpu !=  NO_PROC_ID){
		unsigned char c;

		cpu_tasks[cpu].pid = extern_pid;
		cpu_tasks[cpu].task = task;
		inited_cpus++;
		init_tasks[cpu] = task;
		task->processor = cpu;
		write(task->thread.switch_pipe[1], &c, sizeof(c));
	}
#endif
	return(extern_pid);
}

int kernel_thread1(int (*fn)(void *), void * arg, unsigned long flags, 
		   int cpu, int *extern_pid_out)
{
	struct task_struct *new_task;
	int pid, extern_pid;

	pid = do_fork(CLONE_VM | flags, 0, NULL, 0);
	if(pid < 0) panic("do_fork failed in kernel_thread");
	new_task = get_task(pid, 1);
	current->thread.request.op = OP_THREAD;
	current->thread.request.u.thread.proc = fn;
	current->thread.request.u.thread.arg = arg;
	current->thread.request.u.thread.flags = flags;
	current->thread.request.u.thread.new_task = new_task;
	current->thread.request.u.thread.cpu = cpu;
	usr1_pid(getpid());
	extern_pid = current->thread.request.u.thread.new_pid;
	if(extern_pid < 0){
		printk(KERN_ERR "Kernel thread failed : errno = %d\n", 
		       -extern_pid);
		return(extern_pid);
	}
	if(extern_pid_out != NULL) *extern_pid_out = extern_pid;
	current->thread.prev_sched = NULL;
	return(pid);
}

int kernel_thread(int (*fn)(void *), void * arg, unsigned long flags)
{
	return(kernel_thread1(fn, arg, flags, -1, NULL));
}

void switch_mm(struct mm_struct *prev, struct mm_struct *next, 
	       struct task_struct *tsk, unsigned cpu)
{
	if (prev != next) 
		clear_bit(cpu, &prev->cpu_vm_mask);
	set_bit(cpu, &next->cpu_vm_mask);
}

void set_current(void *t)
{
	struct task_struct *task = t;

	cpu_tasks[task->processor] = 
		((struct cpu_task) { task->thread.extern_pid, task });
}

void *_switch_to(void *prev, void *next)
{
	struct task_struct *from, *to;
	int vtalrm, alrm;
	char c;

	from = prev;
	to = next;

	to->thread.prev_sched = from;

	if(from->processor == 0) forward_interrupts(to->thread.extern_pid);
	forward_ipi(cpu_data[from->processor].ipi_pipe[0], 
		    to->thread.extern_pid);
	block_signals();

	vtalrm = change_sig(SIGVTALRM, 0);
	alrm = change_sig(SIGALRM, 0);

	c = 0;
	set_current(to);
	if(write(to->thread.switch_pipe[1], &c, sizeof(c)) != sizeof(c))
		panic("write of switch_pipe failed, errno = %d", errno);

	if(from->state == TASK_ZOMBIE) kill_pid(getpid());
	if(read(from->thread.switch_pipe[0], &c, sizeof(c)) != sizeof(c))
		panic("read of switch_pipe failed, errno = %d", errno);

	change_sig(SIGVTALRM, vtalrm);
	change_sig(SIGALRM, alrm);

	flush_tlb_all();
	unblock_signals();

	return(current->thread.prev_sched);
}

void ret_from_sys_call(void)
{
	if(current->need_resched) schedule();
	if(current->sigpending != 0) do_signal(NULL, NULL);
}

void release_thread(struct task_struct *task)
{
	close(task->thread.switch_pipe[0]);
	close(task->thread.switch_pipe[1]);
	kill_pid(task->thread.extern_pid);
}

void exit_thread(void)
{
	unprotect_stack((unsigned long) current);
}

char *generic_stack = NULL;
char *generic_stack_mask = NULL;
int generic_stack_size = 0;
struct sys_pt_regs generic_regs;
struct sys_pt_regs generic_regs_mask;

void set_syscall_regs(void *t)
{
	struct sys_pt_regs *regs;
	int i;
	struct task_struct *task = t;

	regs = &task->thread.syscall_regs;
	for(i = 0; i < sizeof(regs->regs)/sizeof(regs->regs[0]); i++){
		task->thread.syscall_regs.regs[i] = generic_regs.regs[i];
		if(generic_regs_mask.regs[i]) 
			task->thread.syscall_regs.regs[i] += 
				task->thread.kernel_stack + 2 * PAGE_SIZE;
	}
}

/* This sigusr1 business works around a bug in gcc's -pg support.  
 * Normally a procedure's mcount call comes after esp has been copied to 
 * ebp and the new frame is constructed.  With procedures with no locals,
 * the mcount comes before, as the first thing that the procedure does.
 * When that procedure is main for a thread, ebp comes in as NULL.  So,
 * when mcount dereferences it, it segfaults.  So, UML works around this
 * by adding a non-optimizable local to the various trampolines, fork_tramp
 * and outer_tramp below, and exec_tramp.
 */

static int sigusr1 = SIGUSR1;

int fork_tramp(void *stack)
{
	int sig = sigusr1;

	block_signals();
	init_new_thread(stack, finish_fork_handler);

	kill(getpid(), sig);
	return(0);
}

int copy_thread(int nr, unsigned long clone_flags, unsigned long sp,
		unsigned long stack_top, struct task_struct * p, 
		struct pt_regs *regs)
{
	int new_pid, clone_vm;
	unsigned long stack;

	p->thread = (struct thread_struct) INIT_THREAD;
	p->thread.kernel_stack = (unsigned long) p + 2 * PAGE_SIZE;
	p->thread.tracing = current->thread.forking;
	set_syscall_regs(p);
	if(pipe(p->thread.switch_pipe) < 0)
		panic("copy_thread : pipe failed");
	if(current->thread.forking){
		stack = alloc_stack();
		clone_vm = (p->mm == current->mm);
		p->thread.temp_stack = stack;
		new_pid = start_fork_tramp((void *) p->thread.kernel_stack,
					   stack, clone_vm, fork_tramp);
		if(new_pid < 0){
			printk(KERN_ERR "copy_thread : clone failed - "
			       "errno = %d\n", -new_pid);
			return(new_pid);
		}

		p->thread.tracing = 0;
		p->thread.process_regs = current->thread.process_regs;
		UM_SET_SYSCALL_RETURN(&p->thread.process_regs, 0);
		if(sp != 0) UM_SP(&p->thread.process_regs) = sp;
		p->thread.extern_pid = new_pid;

		current->thread.request.op = OP_FORK;
		current->thread.request.u.fork.pid = new_pid;
		usr1_pid(getpid());
	}
	current->need_resched = 1;
	return(0);
}

void tracing_reboot(void)
{
	current->thread.request.op = OP_REBOOT;
	usr1_pid(getpid());
}

void tracing_halt(void)
{
	current->thread.request.op = OP_HALT;
	usr1_pid(getpid());
}

void tracing_cb(void (*proc)(void *), void *arg)
{
	if(getpid() == tracing_pid){
		(*proc)(arg);
	}
	else {
		current->thread.request.op = OP_CB;
		current->thread.request.u.cb.proc = proc;
		current->thread.request.u.cb.arg = arg;
		usr1_pid(getpid());
	}
}

int do_proc_op(void *t, int proc_id)
{
	struct task_struct *task;
	struct thread_struct *thread;
	int op, pid;

	task = t;
	thread = &task->thread;
	op = thread->request.op;
	switch(op){
	case OP_NONE:
	case OP_TRACE_ON:
		break;
	case OP_EXEC:
		{
			int new_pid = thread->request.u.exec.pid;
			do_exec(thread->extern_pid, new_pid);
			thread->extern_pid = new_pid;
			cpu_tasks[task->processor].pid = new_pid;
			break;
		}
	case OP_THREAD:
		pid = start_kernel_thread(thread->request.u.thread.new_task,
					  thread->request.u.thread.proc,
					  thread->request.u.thread.arg,
					  thread->request.u.thread.cpu);
		thread->request.u.thread.new_pid = pid;
		break;
	case OP_FORK:
		attach_process(thread->request.u.fork.pid);
		break;
	case OP_CB:
		(*thread->request.u.cb.proc)(thread->request.u.cb.arg);
		break;
	case OP_REBOOT:
	case OP_HALT:
		break;
	default:
		tracer_panic("Bad op in do_proc_op");
		break;
	}
	thread->request.op = OP_NONE;
	return(op);
}

unsigned long stack_sp(unsigned long page)
{
	return(page + PAGE_SIZE - sizeof(void *));
}

int current_pid(void)
{
	return(current->pid);
}

void cpu_idle(void)
{
 	if (current->processor == 0) idle_timer();

	atomic_inc(&init_mm.mm_count);
	current->mm = &init_mm;
	current->active_mm = &init_mm;

	while(1){
		/* endless idle loop with no priority at all */
		current->nice = 20;
		current->counter = -100;

		/*
		 * although we are an idle CPU, we do not want to
		 * get into the scheduler unnecessarily.
		 */
		if (current->need_resched) {
			schedule();
			check_pgt_cache();
		}
		idle_sleep(10);
	}
}

int page_size(void)
{
	return(PAGE_SIZE);
}

int page_mask(void)
{
	return(PAGE_MASK);
}

unsigned long um_virt_to_phys(void *t, unsigned long addr)
{
	struct task_struct *task;
	pgd_t *pgd;
	pmd_t *pmd;
	pte_t *pte;

	task = t;
	if(task->mm == NULL) return(0xffffffff);
	pgd = pgd_offset(task->mm, addr);
	pmd = pmd_offset(pgd, addr);
	if(!pmd_present(*pmd)) return(0xffffffff);
	pte = pte_offset(pmd, addr);
	if(!pte_present(*pte)) return(0xffffffff);
	return((pte_val(*pte) & PAGE_MASK) + (addr & ~PAGE_MASK));
}

char *current_cmd(void)
{
#ifdef CONFIG_SMP
	return("(Unknown)");
#else
	unsigned long addr;

	if((addr = um_virt_to_phys(current, 
				   current->mm->arg_start)) == 0xffffffff) 
		return("(Unknown)");
	else return((char *) addr);
#endif
}

void force_sigbus(void)
{
	printk(KERN_ERR "Killing pid %d because of a lack of memory\n", 
	       current->pid);
	lock_kernel();
	sigaddset(&current->pending.signal, SIGBUS);
	recalc_sigpending(current);
	current->flags |= PF_SIGNALED;
	do_exit(SIGBUS | 0x80);
}

void finish_fork_handler(int sig)
{
	suspend_new_thread(current->thread.switch_pipe[0]);
	
	force_flush_all();
	if(current->mm != current->p_pptr->mm)
		protect(uml_physmem, high_physmem - uml_physmem, 1, 1, 0);
	task_protections((unsigned long) current);
	if(current->thread.prev_sched != NULL)
		schedule_tail(current->thread.prev_sched);
	current->thread.prev_sched = NULL;

	free_page(current->thread.temp_stack);
	change_sig(SIGUSR1, 1);
	unblock_signals();
	set_user_mode(current, 1, 1);
}

void *process_state(void *t)
{
	struct task_struct *task = t ? t : current;

	return(&task->thread.process_regs);
}

struct sys_pt_regs *syscall_state(void *t, void **stack_out, int *size_out)
{
	struct task_struct *task;

	task = t;
	*stack_out = generic_stack;
	*size_out = generic_stack_size;
	return(&task->thread.syscall_regs);
}

int get_repeat_syscall(void *t)
{
	struct task_struct *task = t;

	return(task->thread.repeat_syscall);
}

void set_repeat_syscall(void *t, int again)
{
	struct task_struct *task = t ? t : current;

	task->thread.repeat_syscall = again;
}

void dump_thread(struct pt_regs *regs, struct user *u)
{
}

void enable_hlt(void)
{
	panic("enable_hlt");
}

void disable_hlt(void)
{
	panic("disable_hlt");
}

extern int signal_frame_size;

void interrupt_end(void)
{
	if(current->need_resched) schedule();
	do_signal(NULL, NULL);
}

void *um_kmalloc(int size)
{
	return(kmalloc(size, GFP_KERNEL));
}

unsigned long get_fault_addr(void)
{
	return((unsigned long) current->thread.fault_addr);
}

EXPORT_SYMBOL(get_fault_addr);

int singlestepping(void *t)
{
	struct task_struct *task;
	int ret;

	task = (struct task_struct *) t;
	ret = (task->ptrace & PT_DTRACE);
	task->ptrace &= ~PT_DTRACE;
	return(ret);
}

void not_implemented(void)
{
	printk(KERN_DEBUG "Something isn't implemented in here\n");
}

EXPORT_SYMBOL(not_implemented);

void *diff_stacks(int size, char *stack1, struct sys_pt_regs *regs1, 
		  char *stack2, struct sys_pt_regs *regs2, char **mask_out,
		  struct sys_pt_regs *regs_out, 
		  struct sys_pt_regs *regs_mask_out)
{
	char *mask;
	void *new;
	unsigned long s1, s2, n1, n2, off1, off2, i;

	s1 = (unsigned long) stack1;
	s2 = (unsigned long) stack2;
	new = malloc(size);
	mask = malloc(size);
	if((new == NULL) || (mask == NULL)){
		perror("diff_stacks : allocating new stack and mask");
		exit(1);
	}
	memset(mask, 0, size);
	for(i = PAGE_SIZE - size; i < PAGE_SIZE - sizeof(void *); i++){
		/* This is horribly word-length- and byte-order-dependent */
		n1 = stack1[i] | (stack1[i + 1] << 8) |
			(stack1[i + 2] << 16) | stack1[i + 3] << 24;
		n2 = stack2[i] | (stack2[i + 1] << 8) |
			(stack2[i + 2] << 16) | stack2[i + 3] << 24;

		/* Internal pointers have to be different on different
		 * stacks, and they have to point to the stack page.  If not,
		 * then keep looking.
		 */
		if((n1 == n2) || ((n1 & PAGE_MASK) != s1) || 
		   ((n2 & PAGE_MASK) != s2)) continue;

		/* The offsets have to be the same and they have to point
		 * within the used area of the stack.
		 */
		off1 = n1 & ~PAGE_MASK;
		off2 = n2 & ~PAGE_MASK;
		if((off1 == off2) && (off1 > PAGE_SIZE - size)){
			*((unsigned long *) &stack1[i]) -= s1 + PAGE_SIZE;
			mask[i - (PAGE_SIZE - size)] = 1;
			i += sizeof(unsigned long);
		}
	}
	memcpy((char *) new, &stack1[PAGE_SIZE - size], size);
	for(i = 0; i < sizeof(regs1->regs)/sizeof(regs1->regs[0]); i++){
		regs_out->regs[i] = regs1->regs[i];
		regs_mask_out->regs[i] = 0;
		if((regs1->regs[i] == regs2->regs[i]) || 
		   ((regs1->regs[i] & PAGE_MASK) != s1) || 
		   ((regs2->regs[i] & PAGE_MASK) != s2)) continue;
		off1 = regs1->regs[i] & ~PAGE_MASK;
		off2 = regs2->regs[i] & ~PAGE_MASK;
		if((off1 == off2) && (off1 >= PAGE_SIZE - size)){
			regs_out->regs[i] = regs1->regs[i] - s1 - PAGE_SIZE;
			regs_mask_out->regs[i] = 1;
		}
	}
	*mask_out = mask;
	return(new);
}

void setup_kernel_stack(void)
{
	struct sys_pt_regs regs1, regs2;
	char *stack1, *stack2;
	int size;

	size = get_one_stack(syscall_handler, NULL, &stack1, &regs1);
	if(get_one_stack(syscall_handler, NULL, &stack2, &regs2) != size){
		printf("setup_kernel_stack : differing stack sizes\n");
		exit(1);
	}

	generic_stack = diff_stacks(size, stack1, &regs1, stack2, &regs2, 
				    &generic_stack_mask, &generic_regs, 
				    &generic_regs_mask);
	generic_stack_size = size;

	if((munmap(stack1, PAGE_SIZE) < 0) || 
	   (munmap(stack2, PAGE_SIZE) < 0)){
		perror("setup_kernel_stack : unmapping temp stacks");
		exit(1);
	}
}

int user_context(unsigned long sp)
{
	return((sp & (PAGE_MASK << 1)) != current->thread.kernel_stack);
}

int get_restore_regs(void *t)
{
	struct task_struct *task = t;

	return(task->thread.request.u.tracing.restore_regs);
}

extern void remove_umid_dir(void);
__uml_exitcall(remove_umid_dir);

extern exitcall_t __uml_exitcall_begin, __uml_exitcall_end;

void do_uml_exitcalls(void)
{
	exitcall_t *call;

	call = &__uml_exitcall_end;
	while (--call >= &__uml_exitcall_begin)
		(*call)();
}

extern exitcall_t __exitcall_begin, __exitcall_end;

void do_exitcalls(void)
{
	exitcall_t *call;

	call = &__exitcall_end;
	while (--call >= &__exitcall_begin)
		(*call)();
	do_uml_exitcalls();
}

void *round_up(unsigned long addr)
{
	return(ROUND_UP(addr));
}

void *round_down(unsigned long addr)
{
	return(ROUND_DOWN(addr));
}

char *uml_strdup(char *string)
{
	char *new;

	new = kmalloc(strlen(string) + 1, GFP_KERNEL);
	if(new == NULL) return(NULL);
	strcpy(new, string);
	return(new);
}

int jail = 0;

int __init jail_setup(char *line, int *add)
{
	int ok = 1;

	if(jail) return(0);
#ifdef CONFIG_SMP
	printf("'jail' may not used used in a kernel with CONFIG_SMP "
	       "enabled\n");
	ok = 0;
#endif
#ifdef CONFIG_HOSTFS
	printf("'jail' may not used used in a kernel with CONFIG_HOSTFS "
	       "enabled\n");
	ok = 0;
#endif
#ifdef CONFIG_MODULES
	printf("'jail' may not used used in a kernel with CONFIG_MODULES "
	       "enabled\n");
	ok = 0;
#endif	
	if(!ok) exit(1);

	/* CAP_SYS_RAWIO controls the ability to open /dev/mem and /dev/kmem.
	 * Removing it from the bounding set eliminates the ability of anything
	 * to acquire it, and thus read or write kernel memory.
	 */
	cap_lower(cap_bset, CAP_SYS_RAWIO);
	jail = 1;
	return(0);
}

__uml_setup("jail", jail_setup,
"jail\n"
"    Enables the protection of kernel memory from processes\n\n"
);

static void mprotect_kernel_mem(int w, int delay_signals)
{
	unsigned long start, end, flags = 0;
	int alrm = 0, vtalrm = 0;

	if(!jail || (current == &init_task)) return;

	if(delay_signals){
		local_irq_save(flags);
		alrm = change_sig(SIGALRM, 0);
		vtalrm = change_sig(SIGVTALRM, 0);
	}

	start = (unsigned long) current + PAGE_SIZE;
	end = (unsigned long) current + PAGE_SIZE * 4;
	protect(uml_physmem, start - uml_physmem, 1, w, 1);
	protect(end, high_physmem - end, 1, w, 1);

	start = (unsigned long) ROUND_DOWN(&_stext);
	end = (unsigned long) ROUND_UP(&_etext);
	protect(start, end - start, 1, w, 1);

	start = (unsigned long) ROUND_DOWN(&_unprotected_end);
	end = (unsigned long) ROUND_UP(&_edata);
	protect(start, end - start, 1, w, 1);

	start = (unsigned long) ROUND_DOWN(&__bss_start);
	end = (unsigned long) ROUND_UP(brk_start);
	protect(start, end - start, 1, w, 1);

	mprotect_kernel_vm(w);

	if(delay_signals){
		local_irq_restore(flags);
		change_sig(SIGALRM, alrm);
		change_sig(SIGVTALRM, vtalrm);
	}
}

void unprotect_kernel_mem(int delay_signals)
{
	mprotect_kernel_mem(1, delay_signals);
}

void protect_kernel_mem(int delay_signals)
{
	mprotect_kernel_mem(0, delay_signals);
}

/*
 * Overrides for Emacs so that we follow Linus's tabbing style.
 * Emacs will notice this stuff at the end of the file and automatically
 * adjust the settings for this buffer only.  This must remain at the end
 * of the file.
 * ---------------------------------------------------------------------------
 * Local variables:
 * c-file-style: "linux"
 * End:
 */
