/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#ifndef __UM_UACCESS_H
#define __UM_UACCESS_H

#include "linux/string.h"
#include "asm/processor.h"
#include "asm/errno.h"

#define VERIFY_READ 0
#define VERIFY_WRITE 1

/*
 * The fs value determines whether argument validity checking should be
 * performed or not.  If get_fs() == USER_DS, checking is performed, with
 * get_fs() == KERNEL_DS, checking is bypassed.
 *
 * For historical reasons, these macros are grossly misnamed.
 */

#define MAKE_MM_SEG(s)	((mm_segment_t) { (s) })


#define KERNEL_DS	MAKE_MM_SEG(0xFFFFFFFF)
#define USER_DS		MAKE_MM_SEG(PAGE_OFFSET)

#define get_ds()	(KERNEL_DS)
#define get_fs()	(current->addr_limit)
#define set_fs(x)	(current->addr_limit = (x))

extern unsigned long end_vm;
extern unsigned long physmem;

#define overlaps_kernel(addr, size) \
        ((((addr) <= physmem) && ((addr) + (size) > physmem)) || \
	 ((physmem <= (addr)) && (end_vm > (addr))))

#define access_ok(type, addr, size) \
        (((unsigned long) (addr) <= ((unsigned long) (addr) + (size))) && \
         ((unsigned long) (addr) < TASK_SIZE) && \
         (((unsigned long) (addr) + (size)) < TASK_SIZE))

static inline int verify_area(int type, const void * addr, unsigned long size)
{
	return(access_ok(type, addr, size) ? 0 : -EFAULT);
}

#define segment_eq(a, b) (1)

extern void *get_fault_addr(void);
extern void set_fault_addr(void *addr);

static inline int __copy_from_user(void *to, const void *from, int n)
{
	int ret = 0;

	set_fault_addr(&&error);
	memcpy(to, from, n);
	goto out;
 error:
	ret = n - ((unsigned long) get_fault_addr() - (unsigned long) from);
 out:
	set_fault_addr(NULL);
	return(ret);
}

static inline int copy_from_user(void *to, const void *from, int n)
{
	return(access_ok(VERIFY_READ, from, n) ?
	       __copy_from_user(to, from, n) : \
	       n);
}

static inline int __copy_to_user(void *to, const void *from, int n)
{
	int ret = 0;

	set_fault_addr(&&error);
	memcpy(to, from, n);
	goto out;
 error:
	ret = n - ((unsigned long) get_fault_addr() - (unsigned long) to);
 out:
	set_fault_addr(NULL);
	return(ret);
}

static inline int copy_to_user(void *to, const void *from, int n)
{
	return(access_ok(VERIFY_WRITE, to, n) ?
	       __copy_from_user(to, from, n) : \
	       n);
}

#define __get_user(x, ptr) \
({ \
        __label__ out; \
        __typeof__(ptr) __private_ptr = ptr; \
        __typeof__(*(__private_ptr)) __private_val; \
        int __private_ret = -EFAULT; \
        (x) = 0; \
        current->thread.fault_addr = &&out; \
        memcpy(&__private_val, (__private_ptr), sizeof(*(__private_ptr))); \
        (x) = (__typeof__(*(__private_ptr))) __private_val; \
        __private_ret = 0; \
 out: \
        current->thread.fault_addr = NULL; \
        __private_ret; \
}) 

#define get_user(x, ptr) \
({ \
        __typeof__((*ptr)) *private_ptr = (ptr); \
        (access_ok(VERIFY_READ, private_ptr, sizeof(x)) ? \
	 __get_user(x, private_ptr) : ((x) = 0, -EFAULT)); \
})

#define __put_user(x, ptr) \
({ \
        __label__ out; \
        __typeof__(ptr) __private_ptr = ptr; \
        __typeof__(*(__private_ptr)) __private_val; \
        int __private_ret = -EFAULT; \
        current->thread.fault_addr = &&out; \
        __private_val = (__typeof__(*(__private_ptr))) (x); \
        memcpy((__private_ptr), &__private_val, sizeof(*(__private_ptr))); \
        __private_ret = 0; \
 out: \
        current->thread.fault_addr = NULL; \
        __private_ret; \
})

#define put_user(x, ptr) \
({ \
        __typeof__(*(ptr)) *private_ptr = (ptr); \
        (access_ok(VERIFY_WRITE, private_ptr, sizeof(x)) ? \
	 __put_user(x, private_ptr) : -EFAULT); \
})

#define __strncpy_from_user(dst, src, count) \
({ __label__ out; \
   int __private_ret = -EFAULT; \
   current->thread.fault_addr = &&out; \
   strncpy(dst, src, count); \
   __private_ret = strlen(dst); \
 out: \
   current->thread.fault_addr = NULL; \
   __private_ret; \
})

#define strncpy_from_user(dst, src, count) \
        (access_ok(VERIFY_READ, src, 1) ? \
         __strncpy_from_user(dst, src, count) : \
         -EFAULT)

#define __clear_user(mem, len) \
({ __label__ error, out; \
   int __private_ret = 0; \
   current->thread.fault_addr = &&error; \
   memset((mem), 0, (len)); \
   goto out; \
 error: \
   __private_ret = (len) - ((unsigned long) current->thread.fault_addr - \
			    (unsigned long) (mem)); \
 out: \
   current->thread.fault_addr = NULL; \
   __private_ret; \
})

#define clear_user(mem, len) \
	(access_ok(VERIFY_WRITE, mem, len) ? __clear_user(mem, len) : len)

#define strnlen_user(str, n) \
({ __label__ out, error; \
   int __private_ret = 0; \
   current->thread.fault_addr = &&error; \
   __private_ret = strlen(str) + 1; \
   goto out; \
 error: \
    __private_ret = (unsigned long) current->thread.fault_addr - \
	    (unsigned long) str; \
 out: \
   current->thread.fault_addr = NULL; \
   __private_ret; \
})


#define strlen_user(str) strnlen_user(str, ~0UL >> 1)

struct exception_table_entry
{
        unsigned long unused;
};

#endif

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
