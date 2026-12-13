obj-m := alx_it8617_probe.o
CFLAGS_alx_it8617_probe.o += -DALX_SOURCE_SHA256=\"$(shell sha256sum "$(src)/alx_it8617_probe.c" | cut -d ' ' -f1)\"
KDIR ?= /lib/modules/$(shell uname -r)/build
PREFIX ?= /usr/local
DIAG_DIR := $(DESTDIR)$(PREFIX)/lib/it8617-diag
FOLLOWUP := docs/it8617e-followup
DIAG_SUPPORT := alx_it8617_probe.c Makefile docs/bios-evidence.md \
	docs/diagnostic-protocol.md $(addprefix $(FOLLOWUP)/,report-en.md \
	experiment.md driver-audit.md hardware-evidence.md hardware-observation.csv \
	all-calls.csv unique-registers.md access-comparison.md annotated-disassembly.md \
	open-questions.md)
.PHONY: all clean install-cli
all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules
clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean

install-cli:
	install -Dm755 scripts/it8617-diag "$(DIAG_DIR)/it8617-diag"
	install -Dm644 scripts/observe.py "$(DIAG_DIR)/observe.py"
	set -e; for file in $(DIAG_SUPPORT); do \
		install -Dm644 "$$file" "$(DIAG_DIR)/$$file"; \
	done
	install -d "$(DESTDIR)$(PREFIX)/bin"
	ln -sfn ../lib/it8617-diag/it8617-diag "$(DESTDIR)$(PREFIX)/bin/it8617-diag"
