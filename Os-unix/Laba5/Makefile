obj-m += blkzero.o

.PHONY: all clean

all:
	@build_dir=$$(mktemp -d /tmp/blkzero-XXXXXX) && \
	trap 'rm -rf "$$build_dir"' EXIT && \
	cp blkzero.c Makefile "$$build_dir/" && \
	$(MAKE) -C /lib/modules/$(shell uname -r)/build M="$$build_dir" modules && \
	cp "$$build_dir/blkzero.ko" .

clean:
	rm -f blkzero.ko
