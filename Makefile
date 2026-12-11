
CC = clang
CFLAGS = -m64 -std=c11 -Isrc 
DEBUG_CFLAGS = -DDEBUG -g -O0 -fsanitize=address
RELEASE_CFLAGS = -DNDEBUG -O3

CFLAGS += -Wall -Wextra -pedantic -Wconversion

config ?= debug
 
ifeq ($(config), debug)
	CFLAGS += $(DEBUG_CFLAGS)
else
	CFLAGS += $(RELEASE_CFLAGS)
endif

# OS-Specific Stuff
LFLAGS = 
MKDIR_BIN = 
RM_BIN = 
BIN_EXT = 

ifeq ($(OS), Windows_NT)
	LFLAGS += -lgdi32 -lkernel32 -luser32 -lBcrypt 
	MKDIR_BIN = if not exist bin\$(config) mkdir bin\$(config)
	RM_BIN = rd /s /q bin
	BIN_EXT = .exe
else
	LFLAGS += -lm
	MKDIR_BIN = mkdir -p bin/$(config)
	RM_BIN = rm -r bin
endif

SRC_DIR = src
BIN = bin/$(config)/otf-shenanigans

all: otf-shenanigans 

otf-shenanigans:
	@$(MKDIR_BIN)
	$(CC) $(SRC_DIR)/main.c $(CFLAGS) $(LFLAGS) -o $(BIN)$(BIN_EXT)

clean:
	$(RM_BIN)

.PHONY: all otf-shenanigans clean

