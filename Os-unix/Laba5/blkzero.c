#include <linux/bio.h>
#include <linux/blk-mq.h>
#include <linux/module.h>

static struct blk_mq_tag_set blkzero_tags;
static struct gendisk *blkzero_disk;

static blk_status_t blkzero_queue_rq(struct blk_mq_hw_ctx *hctx,
                                    const struct blk_mq_queue_data *bd)
{
    struct request *rq = bd->rq;
    struct bio *bio;

    if (req_op(rq) != REQ_OP_READ)
        return BLK_STS_NOTSUPP;

    blk_mq_start_request(rq);
    __rq_for_each_bio(bio, rq)
        zero_fill_bio(bio);
    blk_mq_end_request(rq, BLK_STS_OK);
    return BLK_STS_OK;
}

static const struct blk_mq_ops blkzero_queue_ops = {
    .queue_rq = blkzero_queue_rq,
};

static const struct block_device_operations blkzero_disk_ops = {
    .owner = THIS_MODULE,
};

static int __init blkzero_init(void)
{
    int ret;

    ret = blk_mq_alloc_sq_tag_set(&blkzero_tags, &blkzero_queue_ops, 16, 0);
    if (ret)
        return ret;

    blkzero_disk = blk_mq_alloc_disk(&blkzero_tags, NULL, NULL);
    if (IS_ERR(blkzero_disk)) {
        ret = PTR_ERR(blkzero_disk);
        goto free_tags;
    }

    blkzero_disk->fops = &blkzero_disk_ops;
    blkzero_disk->flags = GENHD_FL_NO_PART;
    strscpy(blkzero_disk->disk_name, "blkzero");
    set_capacity(blkzero_disk, 2048);
    set_disk_ro(blkzero_disk, true);

    ret = add_disk(blkzero_disk);
    if (!ret)
        return 0;

    put_disk(blkzero_disk);
free_tags:
    blk_mq_free_tag_set(&blkzero_tags);
    return ret;
}

static void __exit blkzero_exit(void)
{
    del_gendisk(blkzero_disk);
    put_disk(blkzero_disk);
    blk_mq_free_tag_set(&blkzero_tags);
}

module_init(blkzero_init);
module_exit(blkzero_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Read-only zero-filled block device");
