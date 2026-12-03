// SPDX-License-Identifier: GPL-2.0
#include <linux/atomic.h>
#include <linux/interrupt.h>
#include <linux/io.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/poll.h>
#include <linux/sched.h>
#include <linux/slab.h>
#include <linux/uaccess.h>

#define GFX_BATCH_ID 0x47584632
#define GFX_BATCH_STATUS 4
#define GFX_BATCH_DONE BIT(2)

struct gfx_batch {
    void __iomem *regs;
    struct miscdevice dev;
    wait_queue_head_t wait;
    atomic_t pending;
    atomic_t opened;
};

static struct gfx_batch *to_batch(struct file *file)
{
    return container_of(file->private_data, struct gfx_batch, dev);
}

static int batch_open(struct inode *inode, struct file *file)
{
    struct gfx_batch *batch = to_batch(file);

    return atomic_cmpxchg(&batch->opened, 0, 1) ? -EBUSY : 0;
}

static int batch_release(struct inode *inode, struct file *file)
{
    atomic_set(&to_batch(file)->opened, 0);
    return 0;
}

static unsigned int batch_poll(struct file *file, poll_table *table)
{
    struct gfx_batch *batch = to_batch(file);

    poll_wait(file, &batch->wait, table);
    return atomic_read(&batch->pending) ? POLLIN | POLLRDNORM : 0;
}

static ssize_t batch_read(struct file *file, char __user *buffer, size_t size,
                          loff_t *offset)
{
    struct gfx_batch *batch = to_batch(file);
    unsigned int events;

    if (size != sizeof(events))
        return -EINVAL;
    events = atomic_xchg(&batch->pending, 0);
    if (!events)
        return -EAGAIN;
    if (copy_to_user(buffer, &events, sizeof(events))) {
        atomic_add(events, &batch->pending);
        return -EFAULT;
    }
    return sizeof(events);
}

static const struct file_operations batch_fops = {
    .owner = THIS_MODULE,
    .open = batch_open,
    .release = batch_release,
    .poll = batch_poll,
    .read = batch_read,
    .llseek = no_llseek,
};

static irqreturn_t batch_interrupt(int line, void *data)
{
    struct gfx_batch *batch = data;

    if (!(readl(batch->regs + GFX_BATCH_STATUS) & GFX_BATCH_DONE))
        return IRQ_NONE;
    writel(GFX_BATCH_DONE, batch->regs + GFX_BATCH_STATUS);
    readl(batch->regs + GFX_BATCH_STATUS); /* Complete the level IRQ acknowledgement. */
    atomic_inc(&batch->pending);
    wake_up_interruptible(&batch->wait);
    return IRQ_HANDLED;
}

static int batch_probe(struct platform_device *pdev)
{
    struct gfx_batch *batch;
    struct resource *resource;
    int line, error;

    batch = devm_kzalloc(&pdev->dev, sizeof(*batch), GFP_KERNEL);
    if (!batch)
        return -ENOMEM;
    resource = platform_get_resource(pdev, IORESOURCE_MEM, 0);
    batch->regs = devm_ioremap_resource(&pdev->dev, resource);
    if (IS_ERR(batch->regs))
        return PTR_ERR(batch->regs);
    if (readl(batch->regs) != GFX_BATCH_ID)
        return -ENODEV;
    init_waitqueue_head(&batch->wait);
    atomic_set(&batch->pending, 0);
    atomic_set(&batch->opened, 0);
    line = platform_get_irq(pdev, 0);
    if (line < 0)
        return line;
    error = devm_request_irq(&pdev->dev, line, batch_interrupt, 0, "gfx-batch", batch);
    if (error)
        return error;

    batch->dev.minor = MISC_DYNAMIC_MINOR;
    batch->dev.name = "gfx-batch";
    batch->dev.fops = &batch_fops;
    batch->dev.mode = 0600;
    platform_set_drvdata(pdev, batch);
    return misc_register(&batch->dev);
}

static int batch_remove(struct platform_device *pdev)
{
    struct gfx_batch *batch = platform_get_drvdata(pdev);

    if (atomic_read(&batch->opened))
        return -EBUSY;
    misc_deregister(&batch->dev);
    return 0;
}

static const struct of_device_id batch_match[] = {
    { .compatible = "eneb454,gfx-batch" },
    {}
};
MODULE_DEVICE_TABLE(of, batch_match);

static struct platform_driver batch_driver = {
    .probe = batch_probe,
    .remove = batch_remove,
    .driver = {
        .name = "eneb454-gfx-batch",
        .of_match_table = batch_match,
    },
};
module_platform_driver(batch_driver);
MODULE_LICENSE("GPL");
