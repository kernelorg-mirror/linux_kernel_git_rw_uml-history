struct ethertap_data {
	char *dev_name;
	char *addr;
	char *gate_addr;
	void *dev;
	int helper_fd;
};

extern struct net_kern_info ethertap_kern_info;
extern struct net_user_info ethertap_user_info;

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
