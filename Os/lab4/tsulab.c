#include <linux/delay.h>
#include <linux/errno.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/random.h>
#include <linux/workqueue.h>

#define WORK_COUNT       4
#define MAX_ACTIVE_WORKS 2

struct lab_work {
	struct work_struct work;
	unsigned int id;
	unsigned int stages;
	unsigned int stage_ms;
};

static struct workqueue_struct *tsulab_wq;
static struct lab_work works[WORK_COUNT];

static void lab_work_handler(struct work_struct *work)
{
	struct lab_work *item = container_of(work, struct lab_work, work);
	unsigned int stage;

	for (stage = 1; stage <= item->stages; ++stage) {
		pr_info("tsulab: work %u: stage %u/%u\n",
			item->id, stage, item->stages);
		msleep(item->stage_ms);
	}

	pr_info("tsulab: work %u finished (%u/%u stages)\n",
		item->id, item->stages, item->stages);
}

static int __init tsulab_init(void)
{
	unsigned int i;

	tsulab_wq = alloc_workqueue("tsulab_queue", WQ_UNBOUND, MAX_ACTIVE_WORKS);
	if (!tsulab_wq)
		return -ENOMEM;

	pr_info("Welcome to the Tomsk State University\n");

	for (i = 0; i < WORK_COUNT; ++i) {
		works[i].id = i + 1;
		works[i].stages = 2 + (get_random_u32() % 4);
		works[i].stage_ms = 1000 + (get_random_u32() % 2) * 500;
		INIT_WORK(&works[i].work, lab_work_handler);
		queue_work(tsulab_wq, &works[i].work);
	}

	return 0;
}

static void __exit tsulab_exit(void)
{
	flush_workqueue(tsulab_wq);
	destroy_workqueue(tsulab_wq);
	pr_info("tsulab: all %u works finished\n", WORK_COUNT);
	pr_info("Tomsk State University forever!\n");
}

module_init(tsulab_init);
module_exit(tsulab_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Long works in a custom Linux workqueue");
