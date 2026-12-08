#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/printk.h>
#include <linux/proc_fs.h>
#include <linux/uaccess.h>
#include <linux/timekeeping.h>
#include <linux/time.h>          

#define PROC_FILENAME  "tsulab"
#define SESSION_YEAR   2027
#define SESSION_MONTH  1
#define SESSION_DAY    11

static struct proc_dir_entry *proc_file;
static time64_t session_start;  

static ssize_t procfile_read(struct file *file, char __user *buffer,
                             size_t buffer_length, loff_t *offset)
{
    char message[128];
    size_t length;
    time64_t now = ktime_get_real_seconds();
    s64 diff = session_start - now;

    if (*offset != 0)
        return 0;

    if (diff > 0) {
        snprintf(message, sizeof(message),
                 "Seconds until session starts: %lld\n", diff);
    } else {
        snprintf(message, sizeof(message),
                 "The session has already started!\n");
    }

    length = min(strlen(message), buffer_length);

    if (copy_to_user(buffer, message, length))
        return -EFAULT;

    *offset += length;
    return length;
}

static const struct proc_ops proc_file_ops = {
    .proc_read = procfile_read,
};

static int __init tsulab_init(void)
{
    session_start = mktime64(SESSION_YEAR, SESSION_MONTH, SESSION_DAY, 0, 0, 0);   

    proc_file = proc_create(PROC_FILENAME, 0444, NULL, &proc_file_ops);
    if (!proc_file) {
        pr_err("Failed to create /proc/%s\n", PROC_FILENAME);
        return -ENOMEM;
    }

    pr_info("Welcome to the Tomsk State University\n");
    return 0;
}

static void __exit tsulab_exit(void)
{
    proc_remove(proc_file);
    pr_info("Tomsk State University forever!\n");
}

module_init(tsulab_init);
module_exit(tsulab_exit);

MODULE_LICENSE("GPL");
