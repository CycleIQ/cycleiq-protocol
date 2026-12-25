CYCLEIQ_PROTOCOL_DIR ?= external/cycleiq-protocol

APPSRC += $(sort $(wildcard $(CYCLEIQ_PROTOCOL_DIR)/src/*.c $(CYCLEIQ_PROTOCOL_DIR)/gen/*.c))
APPINC += $(CYCLEIQ_PROTOCOL_DIR)/include
