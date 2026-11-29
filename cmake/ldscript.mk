# Wrapper for libopencm3's linker script generation

include $(OPENCM3_DIR)/mk/gcc-config.mk
include $(OPENCM3_DIR)/mk/genlink-config.mk
include $(OPENCM3_DIR)/mk/genlink-rules.mk

.PHONY: ldscript
ldscript: $(LDSCRIPT)
