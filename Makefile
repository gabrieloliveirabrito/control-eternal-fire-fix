
empty :=
space := $(empty) $(empty)

MODULE_NAME := Eternal Fire Fix

SDK_DIR := external/ControlPluginSDK
SDK_INCLUDE := $(SDK_DIR)/src
SDK_LIB := $(SDK_DIR)/libControlPluginSDK.a

CC := x86_64-w64-mingw32-gcc
CXX := x86_64-w64-mingw32-g++

CPPFLAGS := -I$(SDK_INCLUDE) \
            -DORIGINAL_MODULE_NAME='"$(MODULE_NAME)"'

CXXFLAGS := -O2 -Wall -Wextra \
            -static -static-libgcc -static-libstdc++

TARGET := $(MODULE_NAME).dll

PLUGIN_SOURCES := $(shell find src -type f -name '*.cpp')

STEAM_ROOT ?= $(HOME)/.local/share/Steam
CONTROL_DIR ?= $(STEAM_ROOT)/steamapps/common/Control
PLUGIN_DIR := $(CONTROL_DIR)/plugins

.PHONY: all mingw cmake install clean sdk clean-sdk

all: mingw

sdk:
	$(MAKE) -C "$(SDK_DIR)" mingw
	
mingw: sdk
	$(CXX) -shared $(CPPFLAGS) $(CXXFLAGS) \
		$(PLUGIN_SOURCES) "$(SDK_LIB)" -o "$(TARGET)" \
		-ld3d11 -ld3d12 -ldxgi -ld2d1 -ldwrite -luser32 -lgdi32

cmake:
	cmake -B build-cmake -G Ninja \
		-DCMAKE_TOOLCHAIN_FILE="$(CURDIR)/mingw-toolchain.cmake" \
		-DCMAKE_BUILD_TYPE=Release
	cmake --build build-cmake

clean:
	rm -rf build build-cmake "$(TARGET)"

clean-sdk:
	$(MAKE) -C "$(SDK_DIR)" clean

install: mingw
	@test -f "$(TARGET)" || (echo "Erro: DLL não encontrada"; exit 1)
	@test -d "$(CONTROL_DIR)" || (echo "Erro: Control não encontrado"; exit 1)
	@mkdir -p "$(PLUGIN_DIR)"
	@install -m 644 "$(TARGET)" "$(PLUGIN_DIR)/$(TARGET)"
	@cmp -s "$(TARGET)" "$(PLUGIN_DIR)/$(TARGET)" || (echo "Erro: DLL instalada difere da compilada"; exit 1)
	@echo "Plugin instalado e validado: $(PLUGIN_DIR)/$(TARGET)"
