#include <linux/fs.h>
#include <linux/mm.h>

static int mmap_anon(struct file *file, struct vm_area_struct *vma)
{
	loff_t size = vma->vm_end - vma->vm_start;
	int err;

	if(file->private_data == NULL){
		err = shmem_zero_setup(vma);
		if(err)
			return(err);
	}
	else {
		vma->vm_file = file->private_data;
/*		vma->vm_ops = &shmem_vm_ops; */
	}

	file->private_data = vma->vm_file;
	return 0;
}

struct file_operations anon_fops = {
	.mmap 		= mmap_anon,
};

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
