#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/cdev.h>
#include <linux/slab.h>
#include <linux/wait.h>
#include <linux/mutex.h>
#include <linux/device.h>

#define DEVICE_NAME "shubham"
#define CLASS_NAME "queue_class"

// IOCTL commands
#define SET_SIZE_OF_QUEUE _IOW('a', 'a', int)
#define PUSH_DATA _IOW('a', 'b', struct data)
#define POP_DATA _IOR('a', 'c', struct data)

struct data {
    int length;
    char data[0]; // Flexible array member
};

static int major_number;
static struct class *queue_class = NULL;
static struct device *queue_device = NULL;

struct circular_queue {
    char *buffer;
    int head;
    int tail;
    int size;
    int count;
    wait_queue_head_t read_wait;
    struct mutex lock;
};

static struct circular_queue queue;

static int device_open(struct inode *inode, struct file *file) {
    return 0;
}

static int device_release(struct inode *inode, struct file *file) {
    return 0;
}

static long device_ioctl(struct file *file, unsigned int cmd, unsigned long arg) {
    struct data *user_data;
    int ret = 0;

    switch (cmd) {
    case SET_SIZE_OF_QUEUE: {
        int new_size;
        if (copy_from_user(&new_size, (int *)arg, sizeof(int)))
            return -EFAULT;

        if (new_size <= 0)
            return -EINVAL;

        // Free existing buffer if any
        if (queue.buffer)
            vfree(queue.buffer);

        queue.buffer = vmalloc(new_size);
        if (!queue.buffer)
            return -ENOMEM;

        queue.size = new_size;
        queue.head = 0;
        queue.tail = 0;
        queue.count = 0;

        break;
    }

    case PUSH_DATA:
        user_data = (struct data *)arg;
        if (!access_ok(user_data, sizeof(struct data) + user_data->length))
            return -EFAULT;

        mutex_lock(&queue.lock);
        if (user_data->length > queue.size - queue.count) {
            mutex_unlock(&queue.lock);
            return -ENOMEM; // Not enough space
        }

        for (int i = 0; i < user_data->length; i++) {
            queue.buffer[queue.head] = user_data->data[i];
            queue.head = (queue.head + 1) % queue.size;
        }
        queue.count += user_data->length;
        mutex_unlock(&queue.lock);

        // Wake up any waiting readers
        wake_up_interruptible(&queue.read_wait);
        break;

    case POP_DATA:
        user_data = (struct data *)arg;
        if (!access_ok(user_data, sizeof(struct data)))
            return -EFAULT;

        mutex_lock(&queue.lock);
        while (queue.count < user_data->length) {
            mutex_unlock(&queue.lock);
            if (wait_event_interruptible(queue.read_wait, queue.count >= user_data->length))
                return -ERESTARTSYS;
            mutex_lock(&queue.lock);
        }

        for (int i = 0; i < user_data->length; i++) {
            user_data->data[i] = queue.buffer[queue.tail];
            queue.tail = (queue.tail + 1) % queue.size;
        }
        queue.count -= user_data->length;
        mutex_unlock(&queue.lock);
        break;

    default:
        return -ENOTTY;
    }

    return ret;
}

static struct file_operations fops = {
    .owner = THIS_MODULE,
    .open = device_open,
    .release = device_release,
    .unlocked_ioctl = device_ioctl,
};

static int __init queue_init(void) {
    major_number = register_chrdev(0, DEVICE_NAME, &fops);
    if (major_number < 0) {
        printk(KERN_ALERT "Queue device failed to register\n");
        return major_number;
    }

    queue_class = class_create(THIS_MODULE, CLASS_NAME);
    if (IS_ERR(queue_class)) {
        unregister_chrdev(major_number, DEVICE_NAME);
        return PTR_ERR(queue_class);
    }

    queue_device = device_create(queue_class, NULL, MKDEV(major_number, 0), NULL, DEVICE_NAME);
    if (IS_ERR(queue_device)) {
        class_destroy(queue_class);
        unregister_chrdev(major_number, DEVICE_NAME);
        return PTR_ERR(queue_device);
    }

    init_waitqueue_head(&queue.read_wait);
    mutex_init(&queue.lock);
    queue.buffer = NULL;

    printk(KERN_INFO "Queue device initialized\n");
    return 0;
}

static void __exit queue_exit(void) {
    if (queue.buffer)
        vfree(queue.buffer);
    device_destroy(queue_class, MKDEV(major_number, 0));
    class_unregister(queue_class);
    class_destroy(queue_class);
    unregister_chrdev(major_number, DEVICE_NAME);
    printk(KERN_INFO "Queue device removed\n");
}

module_init(queue_init);
module_exit(queue_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("Your Name");
MODULE_DESCRIPTION("Dynamic Circular Queue Character Device");
