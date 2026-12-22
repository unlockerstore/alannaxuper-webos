SDK_DIR ?= $(HOME)/webos-sdk
CROSS   := $(SDK_DIR)/bin/arm-webos-linux-gnueabi-
SYSROOT := $(SDK_DIR)/arm-webos-linux-gnueabi/sysroot
CXX     := $(CROSS)g++
STRIP   := $(CROSS)strip

CXXFLAGS := --sysroot=$(SYSROOT) -std=c++17 -O2 -Wall -Wextra -Wno-unused-function -Wno-psabi -pthread \
            -I$(SYSROOT)/usr/include -I$(SYSROOT)/usr/include/SDL2 \
            -Isrc
LDFLAGS  := --sysroot=$(SYSROOT) -pthread -static-libstdc++ -static-libgcc -Wl,--as-needed \
            -L$(SYSROOT)/usr/lib -L$(SYSROOT)/lib \
            -lSDL2 -lcurl -lumedia_api_c -lumedia_api -lm -ldl -lpthread

SRCS := src/main.cpp src/api.cpp src/font.cpp src/posters.cpp src/history.cpp src/watchlist.cpp src/player.cpp src/ui.cpp
OBJS := $(patsubst src/%.cpp,build/%.o,$(SRCS))
OUT  := build/alannaxuper

.PHONY: all clean

all: $(OUT)

build/%.o: src/%.cpp src/log.hpp src/api.hpp src/font.hpp src/posters.hpp src/history.hpp src/watchlist.hpp src/player.hpp src/ui.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(OUT): $(OBJS)
	$(CXX) $(OBJS) -o $(OUT) $(LDFLAGS)
	$(STRIP) $(OUT)
	ls -lh $(OUT)

clean:
	rm -rf build/*.o build/alannaxuper
