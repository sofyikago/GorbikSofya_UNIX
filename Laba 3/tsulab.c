// SPDX-License-Identifier: GPL-2.0
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/printk.h>
#include <linux/proc_fs.h>
#include <linux/uaccess.h>
#include <linux/version.h>
#include <linux/time.h>
#include <linux/timekeeping.h>

#define SESSION_YEAR  2027
#define SESSION_MONTH 1
#define SESSION_DAY   11

#define TOMSK_UTC_OFFSET (7 * 60 * 60)

static struct proc_dir_entry *proc_file;

static ssize_t procfile_read(struct file *file, char __user *buffer,
			     size_t buffer_length, loff_t *offset)
{
	char message[64];
	size_t length;
	time64_t session_start, seconds_left;

	if (*offset != 0)
		return 0;

	session_start = mktime64(SESSION_YEAR, SESSION_MONTH, SESSION_DAY,
				 0, 0, 0) - TOMSK_UTC_OFFSET;
	seconds_left = session_start - ktime_get_real_seconds();

	if (seconds_left < 0)
		seconds_left = 0;

	snprintf(message, sizeof(message),
		 "Seconds until the session: %lld\n", seconds_left);

	length = min(strlen(message), buffer_length);

	if (copy_to_user(buffer, message, length))
		return -EFAULT;

	*offset += length;
	return length;
}

#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 6, 0)
static const struct proc_ops proc_file_ops = {
	.proc_read = procfile_read,
};
#else
static const struct file_operations proc_file_ops = {
	.read = procfile_read,
};
#endif

static int __init tsulab_init(void)
{
	proc_file = proc_create("tsulab", 0644, NULL, &proc_file_ops);
	if (!proc_file)
		return -ENOMEM;

	pr_info("Welcome to the Tomsk State University\n");
	return 0;
}

static void __exit tsulab_exit(void)
{
	proc_remove(proc_file);
	pr_info("/proc/tsulab removed\n");
	pr_info("Tomsk State University forever!\n");
}

module_init(tsulab_init);
module_exit(tsulab_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("TSU lab: /proc/tsulab shows seconds until the session");
