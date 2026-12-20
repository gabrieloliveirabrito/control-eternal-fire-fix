
SDK_DIR := external/ControlPluginSDK/src
CXX := x86_64-w64-mingw32-g++

CPPFLAGS := -I$(SDK_DIR)
CXXFLAGS := -O2 -Wall -Wextra \
            -static-libgcc -static-libstdc++

TARGET := EternalFireFix.dll

SDK_SOURCES := $(shell find $(SDK_DIR) -type f -name '*.cpp')
PLUGIN_SOURCES := $(shell find src -type f -name '*.cpp')

SOURCES := $(PLUGIN_SOURCES) $(SDK_SOURCES)

STEAM_ROOT ?= $(HOME)/.local/share/Steam
CONTROL_DIR ?= $(STEAM_ROOT)/steamapps/common/Control
PLUGIN_DIR := $(CONTROL_DIR)/plugins
DLL := EternalFireFix.dll

.PHONY: all mingw cmake install clean

all: mingw

mingw:
	$(CXX) -shared $(CPPFLAGS) $(CXXFLAGS) $(SOURCES) -o $(TARGET)

cmake:
	cmake -B build -G Ninja \
		-DCMAKE_TOOLCHAIN_FILE=mingw-toolchain.cmake \
		-DCMAKE_BUILD_TYPE=Release
	cmake --build build

clean:
	rm -rf build $(TARGET)


install: mingw
	@test -f "$(DLL)" || (echo "Erro: DLL não encontrada: $(DLL)"; exit 1)
	@test -d "$(CONTROL_DIR)" || (echo "Erro: Control não encontrado em $(CONTROL_DIR)"; exit 1)
	@mkdir -p "$(PLUGIN_DIR)"
	@install -m 644 "$(DLL)" "$(PLUGIN_DIR)/EternalFireFix.dll"
	@cmp -s "$(DLL)" "$(PLUGIN_DIR)/EternalFireFix.dll" || (echo "Erro: DLL instalada difere da compilada"; exit 1)
	@echo "Plugin instalado e validado: $(PLUGIN_DIR)/EternalFireFix.dll"