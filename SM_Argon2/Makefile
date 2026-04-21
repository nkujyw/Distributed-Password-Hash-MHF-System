RUN     = argon2
BENCH   = bench
GENKAT  = genkat
ARGON2_VERSION ?= ZERO

DESTDIR ?=
PREFIX  ?= /usr

# Increment on an ABI breaking change
ABI_VERSION = 1
DIST = SM_Argon2

# ===== Sources (do NOT put src/opt.c here; it will be appended conditionally) =====
SRC = src/argon2.c src/core.c src/thread.c src/encoding.c \
      src/sm3/sm3.c src/zuc/ZUC.c
SRC_RUN    = src/run.c
SRC_BENCH  = src/bench.c
SRC_GENKAT = src/genkat.c
OBJ = $(SRC:.c=.o)

# ===== Compile flags =====
CFLAGS  += -std=c99 -O3 -march=native -Wall -g -Iinclude -Isrc -Isrc/sm4 -Isrc/sm3 -Isrc/blake2

ifeq ($(NO_THREADS), 1)
CFLAGS  += -DARGON2_NO_THREADS
else
CFLAGS  += -pthread
endif

CI_CFLAGS := $(CFLAGS) -Werror=declaration-after-statement -D_FORTIFY_SOURCE=2 \
             -Wextra -Wno-type-limits -Werror -coverage -DTEST_LARGE_RAM

SRC += src/ref.c

BUILD_PATH  := $(shell pwd)
KERNEL_NAME := $(shell uname -s)
MACHINE_NAME:= $(shell uname -m)

LIB_NAME = argon2
PC_NAME  = lib$(LIB_NAME).pc
PC_SRC   = $(PC_NAME).in

# ===== Shared/Static lib flags per platform =====
ifeq ($(KERNEL_NAME), Linux)
    LIB_EXT := so.$(ABI_VERSION)
    LIB_CFLAGS := -shared -fPIC -fvisibility=hidden -DA2_VISCTL=1
    SO_LDFLAGS := -Wl,-soname,lib$(LIB_NAME).$(LIB_EXT)
    LINKED_LIB_EXT := so
    PC_EXTRA_LIBS ?= -lrt -ldl
endif
ifeq ($(KERNEL_NAME), $(filter $(KERNEL_NAME),DragonFly FreeBSD NetBSD OpenBSD))
    LIB_EXT := so
    LIB_CFLAGS := -shared -fPIC
    PC_EXTRA_LIBS ?=
endif
ifeq ($(KERNEL_NAME), Darwin)
    LIB_EXT := $(ABI_VERSION).dylib
    LIB_CFLAGS = -dynamiclib -install_name $(PREFIX)/$(LIBRARY_REL)/lib$(LIB_NAME).$(LIB_EXT)
    LINKED_LIB_EXT := dylib
    PC_EXTRA_LIBS ?=
endif
ifeq ($(findstring CYGWIN, $(KERNEL_NAME)), CYGWIN)
    LIB_EXT := dll
    LIB_CFLAGS := -shared -Wl,--out-implib,lib$(LIB_NAME).$(LIB_EXT).a
    PC_EXTRA_LIBS ?=
endif
ifeq ($(findstring MINGW, $(KERNEL_NAME)), MINGW)
    LIB_EXT := dll
    LIB_CFLAGS := -shared -Wl,--out-implib,lib$(LIB_NAME).$(LIB_EXT).a
    PC_EXTRA_LIBS ?=
endif
ifeq ($(findstring MSYS, $(KERNEL_NAME)), MSYS)
    LIB_EXT := dll
    LIB_CFLAGS := -shared -Wl,--out-implib,lib$(LIB_NAME).$(LIB_EXT).a
    PC_EXTRA_LIBS ?=
endif
ifeq ($(KERNEL_NAME), SunOS)
    CC := gcc
    CFLAGS += -D_REENTRANT
    LIB_EXT := so
    LIB_CFLAGS := -shared -fPIC
    PC_EXTRA_LIBS ?=
endif

ifeq ($(KERNEL_NAME), Linux)
ifeq ($(CC), clang)
    CI_CFLAGS += -fsanitize=address -fsanitize=undefined
endif
endif

LIB_SH := lib$(LIB_NAME).$(LIB_EXT)
LIB_ST := lib$(LIB_NAME).a
ifdef LINKED_LIB_EXT
LINKED_LIB_SH := lib$(LIB_NAME).$(LINKED_LIB_EXT)
endif

AR = ar
LIBRARIES = $(LIB_SH) $(LIB_ST)
HEADERS   = include/argon2.h
INSTALL   = install

# ===== Installation layout =====
ifeq ($(KERNEL_NAME), $(filter $(KERNEL_NAME),DragonFly FreeBSD))
    BINARY_REL ?= bin
    INCLUDE_REL ?= include
    LIBRARY_REL ?= lib
    PKGCONFIG_REL ?= libdata
else ifeq ($(KERNEL_NAME)-$(MACHINE_NAME), Linux-x86_64)
    BINARY_REL ?= bin
    INCLUDE_REL ?= include
    LIBRARY_REL ?= lib/x86_64-linux-gnu
    PKGCONFIG_REL ?= $(LIBRARY_REL)
else
    BINARY_REL ?= bin
    INCLUDE_REL ?= include
    LIBRARY_REL ?= lib
    PKGCONFIG_REL ?= $(LIBRARY_REL)
endif

INST_INCLUDE   = $(DESTDIR)$(PREFIX)/$(INCLUDE_REL)
INST_LIBRARY   = $(DESTDIR)$(PREFIX)/$(LIBRARY_REL)
INST_BINARY    = $(DESTDIR)$(PREFIX)/$(BINARY_REL)
INST_PKGCONFIG = $(DESTDIR)$(PREFIX)/$(PKGCONFIG_REL)/pkgconfig

# ===== Targets =====
.PHONY: all
all: $(RUN) libs

.PHONY: libs
libs: $(LIBRARIES) $(PC_NAME)

$(RUN): $(SRC) $(SRC_RUN)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ -o $@

$(BENCH): $(SRC) $(SRC_BENCH)
	$(CC) $(CFLAGS) $^ -o $@

$(GENKAT): $(SRC) $(SRC_GENKAT)
	$(CC) $(CFLAGS) $^ -o $@ -DGENKAT

$(LIB_SH): $(SRC)
	$(CC) $(CFLAGS) $(LIB_CFLAGS) $(LDFLAGS) $(SO_LDFLAGS) $^ -o $@

$(LIB_ST): $(OBJ)
	$(AR) rcs $@ $^

.PHONY: clean
clean:
	@echo Cleaning…
	rm -f '$(RUN)' '$(BENCH)' '$(GENKAT)'
	rm -f '$(LIB_SH)' '$(LIB_ST)' kat-argon2* '$(PC_NAME)'
	rm -f testcase
	rm -rf *.dSYM
	$(RM) -f src/*.o src/blake2/*.o src/sm3/*.o src/zuc/*.o
	$(RM) -f kats/kat-* kats/diff* kats/run_* kats/make_*

# pkg-config file generation
SED_COMMANDS  = /^\#\#.*$$/d;
SED_COMMANDS += s\#@PREFIX@\#$(PREFIX)\#g;
SED_COMMANDS += s\#@EXTRA_LIBS@\#$(PC_EXTRA_LIBS)\#g;
SED_COMMANDS += s\#@UPSTREAM_VER@\#$(ARGON2_VERSION)\#g;
SED_COMMANDS += s\#@HOST_MULTIARCH@\#$(LIBRARY_REL)\#g;
SED_COMMANDS += s\#@INCLUDE@\#$(INCLUDE_REL)\#g;

$(PC_NAME): $(PC_SRC)
	sed '$(SED_COMMANDS)' < '$(PC_SRC)' > '$@'

.PHONY: dist
dist:
	cd ..; tar -c --exclude='.??*' -z -f $(DIST)-`date "+%Y%m%d"`.tgz $(DIST)/*


.PHONY: format
format:
	clang-format -style="{BasedOnStyle: llvm, IndentWidth: 4}" \
		-i include/*.h src/*.c src/*.h src/blake2/*.c src/blake2/*.h

.PHONY: install
install: $(RUN) libs
	$(INSTALL) -d $(INST_INCLUDE)
	$(INSTALL) -m 0644 $(HEADERS) $(INST_INCLUDE)
	$(INSTALL) -d $(INST_LIBRARY)
	$(INSTALL) -m 0644 $(LIBRARIES) $(INST_LIBRARY)
ifdef LINKED_LIB_SH
	cd $(INST_LIBRARY) && ln -sf $(notdir $(LIB_SH) $(LINKED_LIB_SH))
endif
	$(INSTALL) -d $(INST_BINARY)
	$(INSTALL) $(RUN) $(INST_BINARY)
	$(INSTALL) -d $(INST_PKGCONFIG)
	$(INSTALL) -m 0644 $(PC_NAME) $(INST_PKGCONFIG)

.PHONY: uninstall
uninstall:
	cd $(INST_INCLUDE) && rm -f $(notdir $(HEADERS))
	cd $(INST_LIBRARY) && rm -f $(notdir $(LIBRARIES) $(LINKED_LIB_SH))
	cd $(INST_BINARY) && rm -f $(notdir $(RUN))
	cd $(INST_PKG_CONFIG) && rm -f $(notdir $(PC_NAME))
