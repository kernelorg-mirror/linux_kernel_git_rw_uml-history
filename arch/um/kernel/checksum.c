#include "asm/uaccess.h"
#include "linux/errno.h"

/*
 * computes a partial checksum, e.g. for TCP/UDP fragments
 */

unsigned int csum_partial(const unsigned char *buff, int len, 
			  unsigned int sum)
{
	/*
	 * Experiments with ethernet and slip connections show that buff
	 * is aligned on either a 2-byte or 4-byte boundary.
	 */
	const unsigned char *end_marker = buff + len;
	const unsigned char *marker = end_marker - (len % 16);
	while (buff < marker) {
		sum += *((unsigned short *)buff)++;
		sum += *((unsigned short *)buff)++;
		sum += *((unsigned short *)buff)++;
		sum += *((unsigned short *)buff)++;
		sum += *((unsigned short *)buff)++;
		sum += *((unsigned short *)buff)++;
		sum += *((unsigned short *)buff)++;
		sum += *((unsigned short *)buff)++;
	}
	marker = end_marker - (len % 2);
	while(buff < marker) {
		sum += *((unsigned short *)buff)++;
	}
	if(end_marker - buff > 0) {
		sum += *buff;                 /* add extra byte seperately */
	}
	return(sum);
}

unsigned int csum_partial_copy_to(const char *src, char *dst, int len, 
				  int sum, int *err_ptr)
{
	if(copy_to_user(dst, src, len)){
		*err_ptr = -EFAULT;
		return(-1);
	}

	return(csum_partial(dst, len, sum));
}

unsigned int csum_partial_copy_from(const char *src, char *dst, int len, 
				    int sum, int *err_ptr)
{
	if(copy_from_user(dst, src, len)){
		*err_ptr = -EFAULT;
		return(-1);
	}

	return(csum_partial(dst, len, sum));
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
