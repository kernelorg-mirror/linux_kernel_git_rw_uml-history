/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <linux/stddef.h>
#include <linux/fs.h>
#include <linux/version.h>
#include <linux/module.h>
#include <linux/init.h>
#include <linux/slab.h>
#include <linux/pagemap.h>
#include <asm/uaccess.h>
#include "hostfs.h"
#include "kern_util.h"
#include "user_util.h"

int hostfs_d_delete(struct dentry *dentry)
{
	return(1);
}

struct dentry_operations hostfs_dentry_ops = {
	d_delete:		hostfs_d_delete,
};

struct hostfs_dir_data {
	struct inode *inode;
	void *stream;
};

static char *root_ino = "/";

#define HOSTFS_SUPER_MAGIC 0x00c0ffee

static struct inode_operations hostfs_iops;
static struct inode_operations hostfs_link_iops;

static int read_inode(struct inode *ino)
{
	return(stat_file(ino->u.generic_ip, (int *) &ino->i_dev, &ino->i_ino, 
			 (int *) &ino->i_mode, (int *) &ino->i_nlink, 
			 &ino->i_uid, &ino->i_gid, 
			 (unsigned long *) &ino->i_size, 
			 &ino->i_atime, &ino->i_mtime, &ino->i_ctime, 
			 (int *) &ino->i_blksize, (int *) &ino->i_blocks));
}

void hostfs_read_inode(struct inode *ino)
{
	read_inode(ino);
}

void hostfs_write_inode(struct inode *ino, int wait)
{
	not_implemented();
}

void hostfs_delete_inode(struct inode *ino)
{
	kfree(ino->u.generic_ip);
	ino->u.generic_ip = NULL;
	clear_inode(ino);
}

int hostfs_statfs(struct super_block *sb, struct statfs *sf)
{
	int err;

	err = do_statfs(sb->s_root->d_inode->u.generic_ip, &sf->f_bsize,
			&sf->f_blocks, &sf->f_bfree, &sf->f_bavail, 
			&sf->f_files, &sf->f_ffree, &sf->f_fsid, 
			sizeof(sf->f_fsid), &sf->f_namelen, sf->f_spare);
	if(err) return(err);
	sf->f_type = HOSTFS_SUPER_MAGIC;
	return(0);
}

int hostfs_remount_fs(struct super_block *sb, int *flag, char *data)
{
	not_implemented();
	return(-EINVAL);
}

static struct super_operations hostfs_sbops = { 
	read_inode:	hostfs_read_inode,
	write_inode:    hostfs_write_inode,
	put_inode:	force_delete,
	delete_inode:	hostfs_delete_inode,
	statfs:		hostfs_statfs,
	remount_fs:     hostfs_remount_fs,
};

loff_t hostfs_llseek(struct file *file, loff_t off, int whence)
{
	int err;

	err = lseek_file((int) file->private_data, off, whence);
	if(err < 0) return(err);
	return(default_llseek(file, off, whence));
}

ssize_t hostfs_read(struct file *file, char *buf, size_t len, loff_t *start)
{
	unsigned long page = __get_free_page(GFP_KERNEL);
	int ret, one_len, n;

	if(page == 0) return(-ENOMEM);
	ret = 0;
	while(len > 0){
		one_len = (len < PAGE_SIZE) ? len : PAGE_SIZE;
		n = read_file((int) file->private_data, start, (void *) page,
			      one_len);
		if(n < 0){
			ret = n;
			break;
		}
		if(copy_to_user(&buf[ret], (void *) page, n)){
			ret = -EFAULT;
			break;
		}
		ret += n;
		len -= n;
		if(n < one_len) break;
	}
	free_page(page);
	return(ret);
}

ssize_t hostfs_write(struct file *file, const char *buf, size_t len, 
		     loff_t *start)
{
	unsigned long page = __get_free_page(GFP_KERNEL);
	int ret, one_len, n;

	if(page == 0) return(-ENOMEM);
	ret = 0;
	while(len > 0){
		one_len = (len < PAGE_SIZE) ? len : PAGE_SIZE;
		if(copy_from_user((void *) page, &buf[ret], one_len)){
			ret = -EFAULT;
			break;
		}		
		n = write_file((int) file->private_data, start, (void *) page,
			       one_len, file->f_flags & O_APPEND);
		if(n < 0){
			ret = n;
			break;
		}
		ret += n;
		len -= n;
		if(n < one_len) break;
	}
	free_page(page);
	return(ret);
}

int hostfs_readdir(struct file *file, void *ent, filldir_t filldir)
{
	struct hostfs_dir_data *data;
	void *dir;
	char *name;
	int error, len;

	data = file->private_data;
	dir = open_dir(data->inode->u.generic_ip, &error);
	if(dir == NULL) return(-error);
	while((name = read_dir(dir, &file->f_pos, &len)) != NULL){
		error = (*filldir)(ent, name, len, file->f_pos, 
				   (unsigned long) data->inode, DT_UNKNOWN);
		if(error) break;
	}
	close_dir(dir);
	return(0);
}

unsigned int hostfs_poll(struct file *file, struct poll_table_struct *table)
{
	not_implemented();
	return(-EINVAL);
}

int hostfs_ioctl(struct inode *ino, struct file *file, unsigned int code,
		 unsigned long data)
{
	not_implemented();
	return(-EINVAL);
}

int hostfs_file_open(struct inode *ino, struct file *file)
{
	int r = 0, w = 0, fd;

	if(file->f_mode & FMODE_READ) r = 1;
	if(file->f_mode & FMODE_WRITE) w = 1;
	fd = open_file(ino->u.generic_ip, r, w);
	if(fd < 0) return(fd);
	file->private_data = (void *) fd;
	return(0);
}

int hostfs_dir_open(struct inode *ino, struct file *file)
{
	struct hostfs_dir_data *data;

	data = kmalloc(sizeof(struct hostfs_dir_data), GFP_KERNEL);
	if(data == NULL) return(-ENOMEM);
	data->inode = ino;
	data->stream = NULL;
	file->private_data = data;
	return(0);	
}

int hostfs_file_release(struct inode *ino, struct file *file)
{
	close_file(file->private_data);
	return(0);
}

int hostfs_dir_release(struct inode *ino, struct file *file)
{
	if(file->private_data == NULL) panic("No private_data");
	kfree(file->private_data);
	file->private_data = NULL;
	return(0);
}

int hostfs_fsync(struct file *file, struct dentry *dentry, int datasync)
{
	not_implemented();
	return(-EINVAL);
}

int hostfs_fasync(int fd, struct file *file, int on)
{
	not_implemented();
	return(-EINVAL);
}

int hostfs_lock(struct file *file, int op, struct file_lock *fl)
{
	not_implemented();
	return(-EINVAL);
}

ssize_t hostfs_readv(struct file *file, const struct iovec *iov, 
		     unsigned long count, loff_t *off)
{
	not_implemented();
	return(-EINVAL);
}

ssize_t hostfs_writev(struct file *file, const struct iovec *iov,
		      unsigned long count, loff_t *off)
{
	not_implemented();
	return(-EINVAL);
}

static struct file_operations hostfs_file_fops = {
	owner:		NULL,
	llseek:		hostfs_llseek,
	read:		hostfs_read,
	write:		hostfs_write,
	poll:		hostfs_poll,
	mmap:		generic_file_mmap,
	open:		hostfs_file_open,
	release:	hostfs_file_release,
	fsync:		hostfs_fsync,
	fasync:		hostfs_fasync,
	lock:		hostfs_lock,
	readv:		hostfs_readv,
	writev:		hostfs_writev,
};

static struct file_operations hostfs_dir_fops = {
	owner:		NULL,
	llseek:		hostfs_llseek,
	read:		hostfs_read,
	write:		hostfs_write,
	readdir:	hostfs_readdir,
	poll:		hostfs_poll,
	ioctl:		hostfs_ioctl,
	mmap:		generic_file_mmap,
	open:		hostfs_dir_open,
	release:	hostfs_dir_release,
	fsync:		hostfs_fsync,
	fasync:		hostfs_fasync,
	lock:		hostfs_lock,
	readv:		hostfs_readv,
	writev:		hostfs_writev,
};

int hostfs_writepage(struct page *page)
{
	not_implemented();
	return(-EINVAL);
}

int hostfs_readpage(struct file *file, struct page *page)
{
	char *buffer;
	long long start;
	int err;

	start = page->index << PAGE_CACHE_SHIFT;
	buffer = kmap(page);
	err = read_file((int) file->private_data, &start, buffer, 
			PAGE_CACHE_SIZE);
	if(err > 0){
		flush_dcache_page(page);
		SetPageUptodate(page);
		if (PageError(page)) ClearPageError(page);
		err = 0;
	}
	kunmap(page);
	UnlockPage(page);
	return(err);
}

int hostfs_prepare_write(struct file *file, struct page *page, unsigned from, 
		  unsigned to)
{
	not_implemented();
	return(-EINVAL);
}

int hostfs_commit_write(struct file *file, struct page *page, unsigned from,
		 unsigned to)
{
	not_implemented();
	return(-EINVAL);
}

static struct address_space_operations hostfs_aops = {
	writepage: 	hostfs_writepage,
	readpage:	hostfs_readpage,
	prepare_write:	hostfs_prepare_write,
	commit_write:	hostfs_commit_write
};

static struct inode *get_inode(struct super_block *sb, const char *path,
			       const char *file, int len, int do_read,
			       int *error)
{
	struct inode *inode;
	int type;
	char *new_path;
	int err = 0, total = len;

	inode = get_empty_inode();
	if(inode == NULL) return(NULL);
	if(path != NULL) total += strlen(path) + 1;
	new_path = kmalloc(total + 1, GFP_KERNEL);
	if(new_path == NULL){
		iput(inode);
		return(NULL);
	}
	*new_path = '\0';
	if(path != NULL){
		strcpy(new_path, path);
		strcat(new_path, "/");
	}
	strncat(new_path, file, len);
	new_path[total] = '\0';
	inode->u.generic_ip = new_path;
	type = file_type(new_path);
	inode->i_sb = sb;
	if(type == HOSTFS_SYMLINK) inode->i_op = &hostfs_link_iops;
	else inode->i_op = &hostfs_iops;
	if(type == HOSTFS_DIR) inode->i_fop = &hostfs_dir_fops;
	else {
		inode->i_fop = &hostfs_file_fops;
		inode->i_mapping->a_ops = &hostfs_aops;
	}
	if(do_read) err = read_inode(inode);
	if(err < 0){
		iput(inode);
		if(error) *error = err;
		return(NULL);
	}
	if(error) *error = 0;
	insert_inode_hash(inode);
	return(inode);
}

int hostfs_create(struct inode *dir, struct dentry *dentry, int mode)
{
	struct inode *inode;
	int error;

	inode = get_inode(dir->i_sb, dir->u.generic_ip, dentry->d_name.name,
			  dentry->d_name.len, 0, &error);
	if(error) return(error);
	error = file_create(inode->u.generic_ip, 
			    mode | S_IRUSR, mode | S_IWUSR, mode | S_IXUSR, 
			    mode | S_IRGRP, mode | S_IWGRP, mode | S_IXGRP, 
			    mode | S_IROTH, mode | S_IWOTH, mode | S_IXOTH);
	if(!error) error = read_inode(inode);
	if(error){
		iput(inode);
		return(error);
	}
	d_instantiate(dentry, inode);
	return(0);
}
 
struct dentry *hostfs_lookup(struct inode *ino, struct dentry *dentry)
{
	struct inode *inode;
	int error;

	inode = get_inode(ino->i_sb, ino->u.generic_ip, dentry->d_name.name,
			  dentry->d_name.len, 1, &error);
	if((error != 0) && (error != -ENOENT)) return(ERR_PTR(error));
	dentry->d_op = &hostfs_dentry_ops;
	d_add(dentry, inode);
	return(NULL);
}

static char *inode_dentry_name(struct inode *ino, struct dentry *dentry)
{
	char *file;
	int len;

	len = strlen(ino->u.generic_ip) + dentry->d_name.len + 1;
	if((file = kmalloc(len + 1, GFP_KERNEL)) == NULL) return(NULL);
	strcpy(file, ino->u.generic_ip);
	strcat(file, "/");
	strncat(file, dentry->d_name.name, dentry->d_name.len);
	file[len] = '\0';
	return(file);
}

int hostfs_link(struct dentry *to, struct inode *ino, struct dentry *from)
{
	char *from_name, *to_name;
	int err;

	if((from_name = inode_dentry_name(ino, from)) == NULL) 
		return(-ENOMEM);
	to_name = to->d_inode->u.generic_ip;
	err = link_file(to_name, from_name);
	kfree(from_name);
	return(err);
}

int hostfs_unlink(struct inode *ino, struct dentry *dentry)
{
	char *file;
	int err;

	if((file = inode_dentry_name(ino, dentry)) == NULL) return(-ENOMEM);
	err = unlink_file(file);
	kfree(file);
	return(err);
}

int hostfs_symlink(struct inode *ino, struct dentry *dentry, const char *to)
{
	char *file;
	int err;

	if((file = inode_dentry_name(ino, dentry)) == NULL) return(-ENOMEM);
	err = make_symlink(file, to);
	kfree(file);
	return(err);
}

int hostfs_mkdir(struct inode *ino, struct dentry *dentry, int mode)
{
	char *file;
	int err;

	if((file = inode_dentry_name(ino, dentry)) == NULL) return(-ENOMEM);
	err = do_mkdir(file, mode);
	kfree(file);
	return(err);
}

int hostfs_rmdir(struct inode *ino, struct dentry *dentry)
{
	char *file;
	int err;

	if((file = inode_dentry_name(ino, dentry)) == NULL) return(-ENOMEM);
	err = do_rmdir(file);
	kfree(file);
	return(err);
}

int hostfs_mknod(struct inode *ino, struct dentry *dentry, int mode, int dev)
{
	not_implemented();
	return(-EINVAL);
}

int hostfs_rename(struct inode *from_ino, struct dentry *from,
		  struct inode *to_ino, struct dentry *to)
{
	char *from_name, *to_name;
	int err;

	if((from_name = inode_dentry_name(from_ino, from)) == NULL)
		return(-ENOMEM);
	if((to_name = inode_dentry_name(to_ino, to)) == NULL){
		kfree(from_name);
		return(-ENOMEM);
	}
	err = rename_file(from_name, to_name);
	kfree(from_name);
	kfree(to_name);
	return(err);
}

void hostfs_truncate(struct inode *ino)
{
	not_implemented();
}

int hostfs_permission(struct inode *ino, int desired)
{
	int r = 0, w = 0, x = 0;

	if(desired & MAY_READ) r = 1;
	if(desired & MAY_WRITE) w = 1;
	if(desired & MAY_EXEC) x = 1;
	return(access_file(ino->u.generic_ip, r, w, x));
}

int hostfs_setattr(struct dentry *dentry, struct iattr *attr)
{
	struct hostfs_iattr attrs;

	attrs.ia_valid = 0;
	if(attr->ia_valid & ATTR_MODE){
		attrs.ia_valid |= HOSTFS_ATTR_MODE;
		attrs.ia_mode = attr->ia_mode;
	}
	if(attr->ia_valid & ATTR_UID){
		attrs.ia_valid |= HOSTFS_ATTR_UID;
		attrs.ia_uid = attr->ia_uid;
	}
	if(attr->ia_valid & ATTR_GID){
		attrs.ia_valid |= HOSTFS_ATTR_GID;
		attrs.ia_gid = attr->ia_gid;
	}
	if(attr->ia_valid & ATTR_SIZE){
		attrs.ia_valid |= HOSTFS_ATTR_SIZE;
		attrs.ia_size = attr->ia_size;
	}
	if(attr->ia_valid & ATTR_ATIME){
		attrs.ia_valid |= HOSTFS_ATTR_ATIME;
		attrs.ia_atime = attr->ia_atime;
	}
	if(attr->ia_valid & ATTR_MTIME){
		attrs.ia_valid |= HOSTFS_ATTR_MTIME;
		attrs.ia_mtime = attr->ia_mtime;
	}
	if(attr->ia_valid & ATTR_CTIME){
		attrs.ia_valid |= HOSTFS_ATTR_CTIME;
		attrs.ia_ctime = attr->ia_ctime;
	}
	if(attr->ia_valid & ATTR_ATIME_SET){
		attrs.ia_valid |= HOSTFS_ATTR_ATIME_SET;
	}
	if(attr->ia_valid & ATTR_MTIME_SET){
		attrs.ia_valid |= HOSTFS_ATTR_MTIME_SET;
	}
	return(set_attr(dentry->d_inode->u.generic_ip, &attrs));
}

int hostfs_getattr(struct dentry *dentry, struct iattr *attr)
{
	not_implemented();
	return(-EINVAL);
}

static struct inode_operations hostfs_iops = {
	create:		hostfs_create,
	lookup:		hostfs_lookup,
	link:		hostfs_link,
	unlink:		hostfs_unlink,
	symlink:	hostfs_symlink,
	mkdir:		hostfs_mkdir,
	rmdir:		hostfs_rmdir,
	mknod:		hostfs_mknod,
	rename:		hostfs_rename,
	truncate:	hostfs_truncate,
	permission:	hostfs_permission,
	setattr:	hostfs_setattr,
	getattr:	hostfs_getattr,
};

int hostfs_readlink(struct dentry *dentry, char *buf, int size)
{
	unsigned long page;
	int err, ret;

	if(size > PAGE_SIZE) return(-EINVAL);
	page = __get_free_page(GFP_KERNEL);
	if(page == 0) return(-ENOMEM);
	err = do_readlink(dentry->d_inode->u.generic_ip, (char *) page, size);
	if(err){
		free_page(page);
		return(err);
	}
	ret = strlen((void *) page);
	if(copy_to_user(buf, (void *) page, strlen((void *) page)))
		ret = -EFAULT;
	free_page(page);
	return(ret);
}

int hostfs_follow_link(struct dentry *dentry, struct nameidata *nd)
{
	void *tmp;
	int err;

	tmp = (void *) __get_free_page(GFP_KERNEL);
	if(tmp == NULL) return(-ENOMEM);
	err = do_readlink(dentry->d_inode->u.generic_ip, tmp, PAGE_SIZE);
	if(err < 0){
		free_page((unsigned long) tmp);
		return(err);
	}
	err = vfs_follow_link(nd, tmp);
	free_page((unsigned long) tmp);
	return(err);
}

static struct inode_operations hostfs_link_iops = {
	readlink:       hostfs_readlink,
	follow_link:    hostfs_follow_link,
};

struct super_block *hostfs_read_super(struct super_block *sb, void *data,
				      int silent)
{
	struct inode * root_inode;

	sb->s_blocksize = 1024;
	sb->s_blocksize_bits = 10;
	sb->s_magic = HOSTFS_SUPER_MAGIC;
	sb->s_op = &hostfs_sbops;
	if((data == NULL) || (*((char *) data) == '\0')) data = root_ino;
	root_inode = get_inode(sb, NULL, data, strlen(data), 1, NULL);
	if(root_inode == NULL) return(NULL);
	sb->s_root = d_alloc_root(root_inode);
	return(sb);
}

DECLARE_FSTYPE(hostfs_type, "hostfs", hostfs_read_super, 0);

static int __init init_hostfs(void)
{
	return register_filesystem(&hostfs_type);
}

static void __exit exit_hostfs(void)
{
	unregister_filesystem(&hostfs_type);
}

module_init(init_hostfs)
module_exit(exit_hostfs)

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
