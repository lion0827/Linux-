#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/uaccess.h>
#include <linux/slab.h>

#define DEVICE_NAME "mychardev"   // 设备节点名称
#define CLASS_NAME  "mychar"      // 类名称
#define BUF_LEN     128           // 缓冲区大小

static int major_num;             // 主设备号
static struct class *my_class = NULL;
static struct device *my_device = NULL;
static struct cdev my_cdev;

static char kernel_buf[BUF_LEN];  // 内核空间缓冲区
static int buf_len = 0;           // 当前有效数据长度

// 打开设备
static int my_open(struct inode *inodep, struct file *filep)
{
    printk(KERN_INFO "mychardev: open called\n");
    return 0;
}

// 释放设备
static int my_release(struct inode *inodep, struct file *filep)
{
    printk(KERN_INFO "mychardev: release called\n");
    return 0;
}

// 从设备读取数据 (内核 -> 用户)
static ssize_t my_read(struct file *filep, char __user *user_buf,
                        size_t count, loff_t *offset)
{
    int ret;
    size_t len_to_read;

    // 如果已经读完了所有数据，返回0表示文件结束
    if (*offset >= buf_len)
        return 0;

    // 确定本次要读取的字节数
    len_to_read = count;
    if (len_to_read > buf_len - *offset)
        len_to_read = buf_len - *offset;

    // 安全地将内核空间数据拷贝到用户空间
    ret = copy_to_user(user_buf, kernel_buf + *offset, len_to_read);
    if (ret != 0) {
        printk(KERN_ALERT "mychardev: Failed to copy data to user\n");
        return -EFAULT;
    }

    *offset += len_to_read;
    printk(KERN_INFO "mychardev: read %zu bytes, offset=%lld\n",
           len_to_read, *offset);
    return len_to_read;
}

// 写入设备 (用户 -> 内核)
static ssize_t my_write(struct file *filep, const char __user *user_buf,
                         size_t count, loff_t *offset)
{
    int ret;
    size_t len_to_write;

    // 限制写入长度不超过缓冲区大小
    if (count >= BUF_LEN)
        len_to_write = BUF_LEN - 1;
    else
        len_to_write = count;

    // 安全地从用户空间拷贝数据到内核空间
    ret = copy_from_user(kernel_buf, user_buf, len_to_write);
    if (ret != 0) {
        printk(KERN_ALERT "mychardev: Failed to copy data from user\n");
        return -EFAULT;
    }

    // 添加字符串结束符，方便后续读取
    kernel_buf[len_to_write] = '\0';
    buf_len = len_to_write;

    printk(KERN_INFO "mychardev: written %zu bytes: \"%s\"\n",
           len_to_write, kernel_buf);
    return len_to_write;
}

// 文件操作结构体，关联我们的函数
static struct file_operations my_fops = {
    .owner   = THIS_MODULE,
    .open    = my_open,
    .release = my_release,
    .read    = my_read,
    .write   = my_write,
};

// 模块加载函数
static int __init my_init(void)
{
    dev_t dev_num;
    int ret;

    printk(KERN_INFO "mychardev: initializing\n");

    // 动态分配设备号
    ret = alloc_chrdev_region(&dev_num, 0, 1, DEVICE_NAME);
    if (ret < 0) {
        printk(KERN_ALERT "mychardev: failed to allocate device number\n");
        return ret;
    }
    major_num = MAJOR(dev_num);
    printk(KERN_INFO "mychardev: allocated major number %d\n", major_num);

    // 初始化cdev并绑定fops
    cdev_init(&my_cdev, &my_fops);
    my_cdev.owner = THIS_MODULE;

    // 将cdev添加到内核
    ret = cdev_add(&my_cdev, dev_num, 1);
    if (ret < 0) {
        printk(KERN_ALERT "mychardev: failed to add cdev\n");
        unregister_chrdev_region(dev_num, 1);
        return ret;
    }

    // 创建设备类（内核6.x只需一个参数——类名）
    my_class = class_create(CLASS_NAME);
    if (IS_ERR(my_class)) {
        printk(KERN_ALERT "mychardev: failed to create class\n");
        cdev_del(&my_cdev);
        unregister_chrdev_region(dev_num, 1);
        return PTR_ERR(my_class);
    }

    // 创建设备节点（自动在/dev下生成）
    my_device = device_create(my_class, NULL, dev_num, NULL, DEVICE_NAME);
    if (IS_ERR(my_device)) {
        printk(KERN_ALERT "mychardev: failed to create device\n");
        class_destroy(my_class);
        cdev_del(&my_cdev);
        unregister_chrdev_region(dev_num, 1);
        return PTR_ERR(my_device);
    }

    printk(KERN_INFO "mychardev: module loaded successfully, "
           "device /dev/%s created\n", DEVICE_NAME);
    return 0;
}

// 模块卸载函数
static void __exit my_exit(void)
{
    dev_t dev_num = MKDEV(major_num, 0);

    printk(KERN_INFO "mychardev: exiting and cleaning up\n");

    // 销毁设备节点和类
    device_destroy(my_class, dev_num);
    class_destroy(my_class);

    // 删除cdev并释放设备号
    cdev_del(&my_cdev);
    unregister_chrdev_region(dev_num, 1);

    printk(KERN_INFO "mychardev: module unloaded\n");
}

module_init(my_init);
module_exit(my_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Your Name");
MODULE_DESCRIPTION("A simple char device driver for kernel 6.x");