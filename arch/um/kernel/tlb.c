/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include "linux/sched.h"
#include "linux/malloc.h"
#include "linux/bootmem.h"
#include "asm/pgtable.h"
#include "asm/pgalloc.h"
#include "asm/a.out.h"
#include "asm/processor.h"
#include "asm/mmu_context.h"
#include "user_util.h"
#include "kern_util.h"
#include "kern.h"

struct mm_struct kernel_maps = EMPTY_MM;

static void fix_range(struct mm_struct *proc_mm, unsigned long start_addr, 
		      unsigned long end_addr)
{
	struct mm_struct *mm;
	pgd_t *npgd, *opgd;
	pmd_t *npmd, *opmd;
	pte_t *npte, *opte, save_npte;
	unsigned long addr;
	int r, w, x;

	if((current->thread.extern_pid != -1) && 
	   (current->thread.extern_pid != getpid()))
		panic("fix_range fixing wrong address space");
	if(current->thread.real_mm->pgd == NULL){
		current->thread.real_mm->pgd = pgd_alloc();
		if(current->thread.real_mm->pgd == NULL) 
			panic("fix_range couldn't allocate pgd");
	}
	mm = proc_mm;
	if(mm == NULL){
		start_addr = start_vm;
		end_addr = end_vm;
	}
	for(addr=start_addr;addr<end_addr;){
		/* These two tests depend on start_vm and end_vm being on
		 * pgdir (4M) boundaries.
		 */
		if(addr == start_vm) mm = &init_mm;
		else if(addr == end_vm) mm = proc_mm;
		npgd = pgd_offset(mm, addr);
		npmd = pmd_offset(npgd, addr);
#ifdef notdef
		if((mm == proc_mm) && pmd_present(*npmd)){
			npte = pte_offset(npmd, addr);
			r = pte_read(*npte);
			w = pte_write(*npte);
			x = pte_exec(*npte);
			if(!pte_dirty(*npte)) w = 0;
			if(!pte_young(*npte)){
				r = 0;
				w = 0;
			}
			if(pte_newpage(*npte)){
				munmap((void *) addr, PAGE_SIZE);
				if(pte_present(*npte))
					map(addr, 
					    page_address(pte_page(*npte)), 
					    PAGE_SIZE, r, w, x);
			}
			else if(pte_newprot(*npte))
				protect(addr, PAGE_SIZE, r, w, x);
			*npte = pte_mkuptodate(*npte);
			addr += PAGE_SIZE;
			continue;
		}
#endif
		opgd = pgd_offset(current->thread.real_mm, addr);
		opmd = pmd_offset(opgd, addr);
		if(pmd_present(*npmd)){
			save_npte = *pte_offset(npmd, addr);
			opte = pte_alloc(opmd, addr);
			if(opte == NULL) 
				panic("pte_alloc failed in fix_range");
			npte = pte_offset(npmd, addr);
			if(pte_write(*npte) != pte_write(save_npte))
				panic("pte writeability changed in fix_range");
			if(pte_present(*npte)){
				r = pte_read(*npte);
				w = pte_write(*npte);
				x = pte_exec(*npte);
				if(!pte_dirty(*npte) && (mm == proc_mm))
					w = 0;
				if(!pte_young(*npte) && (mm == proc_mm))
					r = 0;
				if(mm == &init_mm){
					if((pte_val(*npte) & ~PAGE_MASK) ==
					   pgprot_val(PAGE_KERNEL)){
						r = 1;
						w = 1;
						x = 1;
					}
					else if((pte_val(*npte) & ~PAGE_MASK) == pgprot_val(PAGE_KERNEL_RO)){
						r = 1;
						w = 0;
						x = 1;
					}
				}
				if(pte_val(*opte) != pte_val(*npte)){
					if(!pte_present(*opte))
						map(addr, page_address(pte_page(*npte)), 
						    PAGE_SIZE, r, w, x);
					else if(pte_page(*opte) != 
						pte_page(*npte)){
						munmap((void *) addr,
						       PAGE_SIZE);
						map(addr, page_address(pte_page(*npte)), 
						    PAGE_SIZE, r, w, x);
					}
					else if(pte_val(*opte) != pte_val(*npte)){
						protect(addr, PAGE_SIZE, r, 
							w, x);
					}
					else panic("Don't know why ptes are "
						   "different");
				}
			}
			else if(pte_present(*opte)) 
				munmap((void *) addr, PAGE_SIZE);
			*opte = *npte;
			addr += PAGE_SIZE;
		}
		else {
			if(pmd_present(*opmd)){
				munmap((void *) addr, PTRS_PER_PMD * 
				       PTRS_PER_PTE * PAGE_SIZE);
				pte_free((pte_t *) pmd_page(*opmd));
				*opgd = *npgd;
			}
			addr += PTRS_PER_PMD * PTRS_PER_PTE * PAGE_SIZE;
		}
	}
}

void init_flush_vm(void)
{
	pgd_t *npgd;
	pmd_t *npmd;
	pte_t *npte;
	unsigned long addr;
	int r, w, x;
  
	for(addr=start_vm;addr<end_vm;){
		npgd = pgd_offset(&init_mm, addr);
		npmd = pmd_offset(npgd, addr);
		if(pmd_present(*npmd)){
			npte = pte_offset(npmd, addr);
			if(pte_present(*npte)){
				r = pte_read(*npte);
				w = pte_write(*npte);
				x = pte_exec(*npte);
				if((pte_val(*npte) & ~PAGE_MASK) == pgprot_val(PAGE_KERNEL)){
					r = 1;
					w = 1;
					x = 1;
				}
				else if((pte_val(*npte) & ~PAGE_MASK) == pgprot_val(PAGE_KERNEL_RO)){
					r = 1;
					w = 0;
					x = 1;
				}
				map(addr, page_address(pte_page(*npte)), PAGE_SIZE, r, w, x);
			}
			addr += PAGE_SIZE;
		}
		else addr += PTRS_PER_PMD * PTRS_PER_PTE * PAGE_SIZE;
	}
}

int barriers = 0;
int page_changes = 0;
int page_flushes = 0;
int range_flushes = 0;

void flush_tlb_range(struct mm_struct *mm, unsigned long start, 
		     unsigned long end)
{
	if((mm != NULL) && ((mm != current->mm) ||
			    (atomic_read(&mm->mm_count) > 1))){
		struct mm_changes *changes = mm->context.segments;
		if(changes != NULL){
			changes->barrier = changes->count;
			barriers++;
		}
	}
	if(mm == current->mm) fix_range(mm, start, end);
}

void flush_tlb_mm(struct mm_struct *mm)
{
	flush_tlb_range(mm, 0, STACK_TOP);
}

void flush_tlb_kernel_vm(void)
{
	if(current->mm != NULL){
		struct mm_changes *changes = current->mm->context.segments;
		if((changes == NULL) || 
		   (current->thread.mm_changes < changes->barrier) ||
		   (changes->count - current->thread.mm_changes > 
		    CHANGES_PAGES(changes))){
			range_flushes++;
			fix_range(current->mm, 0, STACK_TOP);
			if(changes != NULL)
				current->thread.mm_changes = changes->count;
		}
		else {
			unsigned long page;
			int i;

			for(i=current->thread.mm_changes;i<changes->count;i++){
				page_flushes++;
				page = CHANGES_PAGE(changes, i);
				fix_range(current->mm, page, page + PAGE_SIZE);
			}
			current->thread.mm_changes = changes->count;
		}
	}
        fix_range(NULL, start_vm, end_vm);
}

void flush_tlb_page(struct vm_area_struct *vma, unsigned long address)
{
	address &= PAGE_MASK;
#ifdef notdef
	if((vma->vm_mm != current->mm) || 
	   (atomic_read(&vma->vm_mm->mm_count) > 1)){
		struct mm_changes *changes = vma->vm_mm->segments;
		if(changes != NULL){
			ADD_CHANGE(changes, address);
			page_changes++;
		}
	}
#endif
	if(vma->vm_mm == current->mm) 
		fix_range(current->mm, address, address + PAGE_SIZE);
}

void flush_tlb_all(void)
{
	flush_tlb_range(current->mm, 0, STACK_TOP);
}

static pgprot_t vm_prot(char r, char w, char x, char p)
{
	if((r == '-') && (w == '-') && (x == '-')) return(PAGE_NONE);
	else if(w == '-') return(PAGE_READONLY);
	else if(p == 'p') return(PAGE_COPY);
	else return(PAGE_SHARED);
}

static unsigned short vm_flags(char r, char w, char x, char p)
{
	unsigned short flags;

	flags = 0;
	if(r == 'r') flags |= VM_READ;
	if(w == 'w') flags |= VM_WRITE;
	if(x == 'x') flags |= VM_EXEC;
	if(p == '-') flags |= VM_SHARED;
	return(flags);
}

static struct vm_area_struct *process_vmas;
static int num_process_vmas = 0;

void add_perm_vma(unsigned long start, unsigned long end, char rperm, 
		  char wperm, char xperm, char private)
{
	struct vm_area_struct *vma;

	vma = &process_vmas[num_process_vmas++];
	*vma = ((struct vm_area_struct) {
		&kernel_maps, start, end, NULL, 
		vm_prot(rperm, wperm, xperm, private), 
		vm_flags(rperm, wperm, xperm, private), 0, NULL, NULL, NULL, 
		NULL, NULL, 0, NULL, 0
	});
	insert_vm_struct(&kernel_maps, vma);
}

void add_process_vmas(void)
{
	unsigned long start, end;
	void *maps;
	char rperm, wperm, xperm, private;
	
	if(process_vmas == NULL){
		int count = 0;

		maps = open_maps();
		while(read_map(maps, NULL, NULL, NULL, NULL, NULL, NULL))
			count++;
		close_maps(maps);
		process_vmas = malloc((count + 1) * sizeof(*process_vmas));
		if(process_vmas == NULL)
			panic("Couldn't allocate process_vmas");
	}
	maps = open_maps();
	while(read_map(maps, &start, &end, &rperm, &wperm, &xperm, &private)){
		if(start == 0x40000000) continue;
		add_perm_vma(start, end, rperm, wperm, xperm, private);
	}
	close_maps(maps);	
}

pgd_t *pgd_offset_proc(struct mm_struct *mm, unsigned long address)
{
	return(pgd_offset(mm, address));
}

pmd_t *pmd_offset_proc(pgd_t *pgd, unsigned long address)
{
	return(pmd_offset(pgd, address));
}

pte_t *pte_offset_proc(pmd_t *pmd, unsigned long address)
{
	return(pte_offset(pmd, address));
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
