# ==============================
# Makefile for multi-arch build with per-run selection
# ==============================
SHELL := /bin/bash

.PHONY: all clean copy_lib select_arch

# 示例列表
EXAMPLES := device_firmware_update \
            device_printf \
	    device_check \
            device_gpio_control \
            grab_image \
            grab_callback \
            device_command_trigger_control \
            device_processing_unit_control \
            device_raw_output_control \
            device_shutter_gain_control \
            device_single_3a_control \
            device_software_trigger_control \
            device_user_data_control \
            device_user_esn_control \
            device_whitebalance_gain_control \
            grab_asynchronous \
            grab_callback_opencv_display \
			firmware_control

# 如果指定 TARGET，只编译指定示例
ifeq ($(TARGET),)
  BUILD_TARGETS := $(EXAMPLES)
else
  BUILD_TARGETS := $(TARGET)
endif

# DEBUG 开关
ifeq ($(DEBUG),1)
  CXXFLAGS += -g -O0
else
  CXXFLAGS += -O2
endif

INC_DIR := ../include
BUILD_ROOT := build

# OpenCV 标志，仅 grab_callback_opencv_display 用
# ==============================
# OpenCV（自动兼容 18.04 / 20.04 / 22.04）
# ==============================
OPENCV_PKG := $(shell pkg-config --exists opencv4 && echo opencv4 || echo opencv)
OPENCV_CXXFLAGS := $(shell pkg-config --cflags $(OPENCV_PKG))
OPENCV_LDFLAGS  := $(shell pkg-config --libs $(OPENCV_PKG))

# ==============================
# 默认目标
# ==============================
all: select_arch $(addprefix $(BUILD_ROOT)/,$(BUILD_TARGETS)) copy_lib
	@ARCH=`cat .arch`; \
	echo "✅ 编译完成！输出在 $(BUILD_ROOT)/$$ARCH"

# ==============================
# 每次运行都选择架构
# ==============================
select_arch:
	@echo "=============================="
	@echo "  请选择编译架构:"
	@echo "  0: x64"
	@echo "  1: x86"
	@echo "  2: arm64"
	@echo "  3: arm32"
	@echo "=============================="
	@read -p "输入数字 [0-3]: " a; \
	if [ "$$a" = "0" ]; then echo x64 > .arch; \
	elif [ "$$a" = "1" ]; then echo x86 > .arch; \
	elif [ "$$a" = "2" ]; then echo arm64 > .arch; \
	elif [ "$$a" = "3" ]; then echo arm32 > .arch; \
	else echo "❌ 输入错误，请输入 0~3"; exit 1; fi; \
	echo "✅ 已选择架构: `cat .arch`"

# ==============================
# 编译每个示例
# ==============================
$(BUILD_ROOT)/%: %/*.cpp | select_arch
	@ARCH=`cat .arch`; \
	OUT_DIR=$(BUILD_ROOT)/$$ARCH; \
	mkdir -p $$OUT_DIR; \
	if [ "$$ARCH" = "x64" ]; then CXX=g++; \
	elif [ "$$ARCH" = "x86" ]; then CXX=i686-linux-gnu-g++; CXXFLAGS_EXTRA=-m32; \
	elif [ "$$ARCH" = "arm64" ]; then CXX=aarch64-linux-gnu-g++; \
	elif [ "$$ARCH" = "arm32" ]; then CXX=arm-linux-gnueabihf-g++; \
	else echo "❌ 无效架构: $$ARCH"; exit 1; fi; \
	SRC=`ls $*/.cpp 2>/dev/null || echo $*/*.cpp`; \
	if [ -z "$$SRC" ]; then echo "⚠️ 没有找到源文件: $*/*.cpp"; exit 1; fi; \
	if [ "$*" = "grab_callback_opencv_display" ]; then \
		CXXFLAGS_FULL="$(CXXFLAGS) $(CXXFLAGS_EXTRA) $(OPENCV_CXXFLAGS) -I$(INC_DIR)"; \
		LDFLAGS_FULL="-L../Libraries/$$ARCH -lNori_Xvision_Std -lpthread -ldl $(OPENCV_LDFLAGS) -Wl,-rpath=\$$ORIGIN"; \
	else \
		CXXFLAGS_FULL="$(CXXFLAGS) $(CXXFLAGS_EXTRA) -I$(INC_DIR)"; \
		LDFLAGS_FULL="-L../Libraries/$$ARCH -lNori_Xvision_Std -lpthread -ldl -Wl,-rpath=\$$ORIGIN"; \
	fi; \
	echo "🔧 编译示例 $* for $$ARCH ..."; \
	$$CXX $$CXXFLAGS_FULL $$SRC -o $$OUT_DIR/$* $$LDFLAGS_FULL; \
	echo "✔️ 生成: $$OUT_DIR/$*"

# ==============================
# 拷贝动态库到 build/ARCH
# ==============================
copy_lib: select_arch
	@ARCH=`cat .arch`; \
	LIB_DIR=../Libraries/$$ARCH; \
	mkdir -p $(BUILD_ROOT)/$$ARCH; \
	echo "📦 拷贝动态库到 $(BUILD_ROOT)/$$ARCH/ ..."; \
	cp $$LIB_DIR/libNori_Xvision_Std.so $(BUILD_ROOT)/$$ARCH/ 2>/dev/null || echo "⚠️ 未找到库文件"; \
	echo "✔️ 动态库拷贝完成"

# ==============================
# 清理
# ==============================
clean:
	rm -rf $(BUILD_ROOT) .arch
	@echo "🧹 已清理 build 目录与架构缓存"
