#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/printk.h>
#include <linux/proc_fs.h>
#include <linux/uaccess.h>
#include <linux/workqueue.h>
#include <linux/slab.h>
#include <linux/mutex.h>
#include <linux/list.h>
#include <linux/delay.h>

#define PROC_FILENAME "tsulab4"
#define MAX_ACTIVE 4     

struct lab_work {
    struct work_struct work;
    struct list_head list;    
    unsigned int id;
    unsigned int stages;
    unsigned int completed;
};

static struct proc_dir_entry *proc_file;
static struct workqueue_struct *tsulab_wq;
static LIST_HEAD(works_list);        
static DEFINE_MUTEX(works_mutex);    
static unsigned int next_work_id = 1; 

static void lab_work_handler(struct work_struct *work)
{
    struct lab_work *item;
    unsigned int stage;

    item = container_of(work, struct lab_work, work);

    pr_info("work %u started, stages: %u\n", item->id, item->stages);

    for (stage = 0; stage < item->stages; ++stage) {
        pr_info("work %u: stage %u/%u\n", item->id, stage + 1, item->stages);
        
        msleep(1000); 
        
        mutex_lock(&works_mutex);
        item->completed = stage + 1;
        mutex_unlock(&works_mutex);
    }

    pr_info("work %u finished\n", item->id);
}

static ssize_t procfile_read(struct file *file, char __user *buffer,
                             size_t buffer_length, loff_t *offset)
{
    char message[512]; 
    size_t length;
    size_t len = 0;
    struct lab_work *item;

    if (*offset != 0)
        return 0;

    mutex_lock(&works_mutex);
    
    len += snprintf(message + len, sizeof(message) - len, "Workqueue Status\n");
    
    if (list_empty(&works_list)) {
        len += snprintf(message + len, sizeof(message) - len, "No works in queue.\n");
    } else {
        list_for_each_entry(item, &works_list, list) {
            len += snprintf(message + len, sizeof(message) - len, 
                            "Work %u: %u/%u stages completed\n", 
                            item->id, item->completed, item->stages);
            if (len >= sizeof(message) - 64) break; 
        }
    }
    
    mutex_unlock(&works_mutex);

    length = min(strlen(message), buffer_length);

    if (copy_to_user(buffer, message, length))
        return -EFAULT;

    *offset += length;
    return length;
}


static ssize_t procfile_write(struct file *file, const char __user *buffer,
                              size_t buffer_length, loff_t *offset)
{
    char kbuf[32];
    int stages;
    int ret;
    struct lab_work *new_work;

    if (buffer_length >= sizeof(kbuf))
        return -EINVAL;

    if (copy_from_user(kbuf, buffer, buffer_length))
        return -EFAULT;
    
    kbuf[buffer_length] = '\0';

    ret = kstrtoint(kbuf, 10, &stages);
    if (ret != 0 || stages <= 0 || stages > 10) {
        pr_err("Invalid stages count. Enter a number from 1 to 10.\n");
        return -EINVAL;
    }

    new_work = kmalloc(sizeof(struct lab_work), GFP_KERNEL);
    if (!new_work)
        return -ENOMEM;

    INIT_WORK(&new_work->work, lab_work_handler);
    
    new_work->stages = stages;
    new_work->completed = 0;
    mutex_lock(&works_mutex);
    new_work->id = next_work_id++;
    list_add_tail(&new_work->list, &works_list); 
    mutex_unlock(&works_mutex);

    if (!queue_work(tsulab_wq, &new_work->work)) {
        mutex_lock(&works_mutex);
        list_del(&new_work->list); 
        mutex_unlock(&works_mutex);
        kfree(new_work);           
        return -EBUSY;             
}
    
    pr_info("Queued new work %u with %d stages\n", new_work->id, stages);

    return buffer_length;
}


static const struct proc_ops proc_file_ops = {
    .proc_read = procfile_read,
    .proc_write = procfile_write, 
};


static int __init tsulab_init(void)
{
    proc_file = proc_create(PROC_FILENAME, 0644, NULL, &proc_file_ops);
    if (!proc_file) {
        pr_err("Failed to create /proc/%s\n", PROC_FILENAME);
        return -ENOMEM;
    }

    tsulab_wq = alloc_workqueue("tsulab_queue", WQ_UNBOUND, MAX_ACTIVE);
    if (!tsulab_wq) {
        pr_err("Failed to create workqueue\n");
        proc_remove(proc_file);
        return -ENOMEM;
    }

    pr_info("Welcome to the Tomsk State University (Insane Berserk Mode)\n");
    pr_info("Write number of stages to /proc/tsulab to start a job.\n");
    return 0;
}

static void __exit tsulab_exit(void)
{
    struct lab_work *item, *tmp;

    pr_info("Waiting for all works to finish\n");
    flush_workqueue(tsulab_wq);

    mutex_lock(&works_mutex);
    list_for_each_entry_safe(item, tmp, &works_list, list) {
        list_del(&item->list);
        kfree(item);
    }
    mutex_unlock(&works_mutex);

    destroy_workqueue(tsulab_wq);
    proc_remove(proc_file);

    pr_info("Tomsk State University forever!\n");
}

module_init(tsulab_init);
module_exit(tsulab_exit);

MODULE_LICENSE("GPL");
