# Makefile for DCE L1/L2 receivers with debug/release builds

CXX := g++
SRC_DIR := ds
BIN_DIR := bin
OBJ_ROOT := obj
PRE_DIR_DEBUG := pre_debug
PRE_DIR_RELEASE := pre_release

CXX_STANDARD := -std=c++20
WARNINGS := -Wall -Wextra -Wpedantic
INCLUDES := -I$(SRC_DIR)
DEBUG_FLAGS := $(CXX_STANDARD) $(WARNINGS) -g -O0 -DDEBUG
RELEASE_FLAGS := $(CXX_STANDARD) $(WARNINGS) -O3 -DNDEBUG
LDFLAGS := -pthread

L1_TARGET := dce_recv_l1
L2_TARGET := dce_recv_l2
L1_MAIN := $(SRC_DIR)/dcel1_main.cpp
L2_MAIN := $(SRC_DIR)/dcel2_main.cpp
SHARED_HEADERS := $(SRC_DIR)/shared_receiver_base.h
# Append any additional shared implementation files to SHARED_SRCS
SHARED_SRCS :=

L1_OBJ_DEBUG := $(OBJ_ROOT)/debug/$(L1_TARGET)/dcel1_main.o
L2_OBJ_DEBUG := $(OBJ_ROOT)/debug/$(L2_TARGET)/dcel2_main.o
L1_OBJ_RELEASE := $(OBJ_ROOT)/release/$(L1_TARGET)/dcel1_main.o
L2_OBJ_RELEASE := $(OBJ_ROOT)/release/$(L2_TARGET)/dcel2_main.o

L1_BIN_DEBUG := $(BIN_DIR)/debug/$(L1_TARGET)
L2_BIN_DEBUG := $(BIN_DIR)/debug/$(L2_TARGET)
L1_BIN_RELEASE := $(BIN_DIR)/release/$(L1_TARGET)
L2_BIN_RELEASE := $(BIN_DIR)/release/$(L2_TARGET)

RESOURCE_FILES := $(strip $(wildcard $(SRC_DIR)/dce_receiver.conf) $(wildcard $(SRC_DIR)/README_RECEIVERS.md))

# Helper macro to map source file paths to object file paths
define map_srcs
$(patsubst $(SRC_DIR)/%.cpp,$(1)/%.o,$(2))
endef

L1_SHARED_DEBUG_OBJS := $(call map_srcs,$(OBJ_ROOT)/debug/$(L1_TARGET),$(SHARED_SRCS))
L2_SHARED_DEBUG_OBJS := $(call map_srcs,$(OBJ_ROOT)/debug/$(L2_TARGET),$(SHARED_SRCS))
L1_SHARED_RELEASE_OBJS := $(call map_srcs,$(OBJ_ROOT)/release/$(L1_TARGET),$(SHARED_SRCS))
L2_SHARED_RELEASE_OBJS := $(call map_srcs,$(OBJ_ROOT)/release/$(L2_TARGET),$(SHARED_SRCS))

L1_DEBUG_OBJS := $(L1_OBJ_DEBUG) $(L1_SHARED_DEBUG_OBJS)
L2_DEBUG_OBJS := $(L2_OBJ_DEBUG) $(L2_SHARED_DEBUG_OBJS)
L1_RELEASE_OBJS := $(L1_OBJ_RELEASE) $(L1_SHARED_RELEASE_OBJS)
L2_RELEASE_OBJS := $(L2_OBJ_RELEASE) $(L2_SHARED_RELEASE_OBJS)

.DEFAULT_GOAL := all

.PHONY: all debug release pre_debug pre_release clean clean_debug clean_release help

all: debug release

debug: pre_debug

release: pre_release

pre_debug: $(L1_BIN_DEBUG) $(L2_BIN_DEBUG)
	@echo "Packaging debug binaries and resources..."
	@mkdir -p $(BIN_DIR)/debug $(PRE_DIR_DEBUG)/bin $(PRE_DIR_DEBUG)/config
	@for file in $(RESOURCE_FILES); do \
		if [ -f $$file ]; then \
			cp $$file $(BIN_DIR)/debug/; \
			cp $$file $(PRE_DIR_DEBUG)/config/; \
		fi; \
	done
	@cp $(L1_BIN_DEBUG) $(PRE_DIR_DEBUG)/bin/
	@cp $(L2_BIN_DEBUG) $(PRE_DIR_DEBUG)/bin/
	@echo "Debug build ready at $(BIN_DIR)/debug and packaged under $(PRE_DIR_DEBUG)/"

pre_release: $(L1_BIN_RELEASE) $(L2_BIN_RELEASE)
	@echo "Packaging release binaries and resources..."
	@mkdir -p $(BIN_DIR)/release $(PRE_DIR_RELEASE)/bin $(PRE_DIR_RELEASE)/config
	@for file in $(RESOURCE_FILES); do \
		if [ -f $$file ]; then \
			cp $$file $(BIN_DIR)/release/; \
			cp $$file $(PRE_DIR_RELEASE)/config/; \
		fi; \
	done
	@cp $(L1_BIN_RELEASE) $(PRE_DIR_RELEASE)/bin/
	@cp $(L2_BIN_RELEASE) $(PRE_DIR_RELEASE)/bin/
	@echo "Release build ready at $(BIN_DIR)/release and packaged under $(PRE_DIR_RELEASE)/"

$(L1_BIN_DEBUG): $(L1_DEBUG_OBJS)
	@mkdir -p $(dir $@)
	@echo "Linking $@"
	@$(CXX) $^ $(LDFLAGS) -o $@

$(L2_BIN_DEBUG): $(L2_DEBUG_OBJS)
	@mkdir -p $(dir $@)
	@echo "Linking $@"
	@$(CXX) $^ $(LDFLAGS) -o $@

$(L1_BIN_RELEASE): $(L1_RELEASE_OBJS)
	@mkdir -p $(dir $@)
	@echo "Linking $@"
	@$(CXX) $^ $(LDFLAGS) -o $@

$(L2_BIN_RELEASE): $(L2_RELEASE_OBJS)
	@mkdir -p $(dir $@)
	@echo "Linking $@"
	@$(CXX) $^ $(LDFLAGS) -o $@

# Debug object files for L1
$(L1_OBJ_DEBUG): $(L1_MAIN) $(SHARED_HEADERS) Makefile
	@mkdir -p $(dir $@)
	@echo "Compiling (debug) $<"
	@$(CXX) $(DEBUG_FLAGS) $(INCLUDES) -c $< -o $@

# Debug object files for L2
$(L2_OBJ_DEBUG): $(L2_MAIN) $(SHARED_HEADERS) Makefile
	@mkdir -p $(dir $@)
	@echo "Compiling (debug) $<"
	@$(CXX) $(DEBUG_FLAGS) $(INCLUDES) -c $< -o $@


# Release object files for L1
$(L1_OBJ_RELEASE): $(L1_MAIN) $(SHARED_HEADERS) Makefile
	@mkdir -p $(dir $@)
	@echo "Compiling (release) $<"
	@$(CXX) $(RELEASE_FLAGS) $(INCLUDES) -c $< -o $@

# Release object files for L2
$(L2_OBJ_RELEASE): $(L2_MAIN) $(SHARED_HEADERS) Makefile
	@mkdir -p $(dir $@)
	@echo "Compiling (release) $<"
	@$(CXX) $(RELEASE_FLAGS) $(INCLUDES) -c $< -o $@


clean:
	@echo "Removing all generated artifacts..."
	@rm -rf $(BIN_DIR) $(OBJ_ROOT) $(PRE_DIR_DEBUG) $(PRE_DIR_RELEASE)

clean_debug:
	@echo "Removing debug artifacts..."
	@rm -rf $(BIN_DIR)/debug $(OBJ_ROOT)/debug $(PRE_DIR_DEBUG)

clean_release:
	@echo "Removing release artifacts..."
	@rm -rf $(BIN_DIR)/release $(OBJ_ROOT)/release $(PRE_DIR_RELEASE)

help:
	@echo "Targets:"
	@echo "  all       - Build debug and release (default)"
	@echo "  debug     - Build debug binaries and package to pre_debug"
	@echo "  release   - Build release binaries and package to pre_release"
	@echo "  pre_debug - Repackage current debug binaries"
	@echo "  pre_release - Repackage current release binaries"
	@echo "  clean     - Remove all generated directories"
	@echo "  clean_debug / clean_release - Remove artifacts for one mode"
	@echo ""
	@echo "Outputs:"
	@echo "  Debug binaries   : $(BIN_DIR)/debug/$(L1_TARGET), $(BIN_DIR)/debug/$(L2_TARGET)"
	@echo "  Release binaries : $(BIN_DIR)/release/$(L1_TARGET), $(BIN_DIR)/release/$(L2_TARGET)"
	@echo "  Packages         : $(PRE_DIR_DEBUG)/, $(PRE_DIR_RELEASE)/"
